#include <SoftwareSerial.h>
#include <DHT.h>

#define DHTTYPE DHT11
#define DHTPIN 2

// Baud del puerto USB (depurador). El codigo viejo usaba 19200; el sistema de turnos usa 115200.
// Pon aqui el que use tu interfaz python: lo unico que cambia es la consola, no los turnos.
const long BAUD_USB = 115200;

SoftwareSerial LoRa(10,11);                 // RX=10, TX=11  hacia el Receptor

// ---------- sistema de turnos ----------
unsigned long turnTime = 0;                 // inicio del turno ACTUAL (se reinicia en cada cesion)
bool myTurn = false;                        // ground empieza con la palabra

// ---------- colas / lineas ----------
const uint8_t maxData = 40;                 // telemetria que podemos acumular
uint8_t count = 0;                          // cuantos hay en cola
String SatDataBuffer[maxData];              // cola FIFO de lineas de bajada
String GCMD;                                // arma un comando entrante del ground

// ---------- sensores y temporizadores ----------
unsigned long intervalDHT = 4000;           // modificable con el comando "7:"
unsigned long lastDHT = 0, LastRAD = 0, LastHB = 0, lastOrbit = 0;
bool DHTRead = false, SendRadar = false, calcularEnSatelite = false;
float limiteTempMedia = 35.0;

const unsigned long intervalRAD    = 3000;  // radar
const unsigned long intervalHB     = 3000;  // heartbeat
const unsigned long intervalOrbita = 5000; // simulacion orbital

// ---------- radar / servo ----------
const int trigPin = 6, echoPin = 5, servoPin = 3;   // servo sin usar: dejar descomentado si hace falta
int Angulo = 0, Direccion = 1;

// ---------- orbita (kepler) ----------
#define DEG2GRAD (PI / 180.0)
const float MU = 398600.4418, RT = 6371.0, A = 6790.0, ECC = 0.0;
const float INC = 97.0 * DEG2GRAD, RA = 30 * DEG2GRAD, ARG = 10 * DEG2GRAD;
const float N = sqrt(MU / (A * A * A));
const float Escala_T = 30;
unsigned long epochMs = 0;

// ---------- medias moviles de temperatura ----------
float ultimos10Temp[10];
int indiceTemp = 0, totalTemperaturas = 0, contadorMediasAltas = 0;
bool alarmaMediaActiva = false;

DHT dht(DHTPIN, DHTTYPE);

// ---------- prototipos (el IDE los genera solo; aqui van explícitos) ----------
void giveTurn(bool mine, unsigned long now);
void SATDownlink();
void GCMDRead();
void GCMDProcessing(const String &CMD);
void SatDataQueue(const String &SensorData);
void SatDataQueueID(const char *id, const String &datos);
void DHTSensor(unsigned long now);
void Heartbeat(unsigned long now);
void ProcesarMediaSatelite(float t);
void Radar(unsigned long now);
void EnviarRAD(int angulo);
float getDistancia();
float limpiarAngulo(float a);
float eqKeplerSolv(float M, float e);
void calcOrbit(float t, float &x, float &y, float &z, float &r);
void datosOrbit();
byte calcularChecksum(const String &Frase);


void setup() {
  Serial.begin(BAUD_USB);                   // depurador / consola
  LoRa.begin(9600);
  dht.begin();

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  turnTime = millis();                      // el original no inicializaba esto
  LastHB   = millis();                      // ni estos dos -> la primera medicion salia instantanea
  lastDHT  = millis();
  epochMs  = millis();
}

void loop() {
  unsigned long now = millis();

  if (myTurn) {
    SATDownlink();                          // vaciamos todo y devolvemos el turno
  } else {
    GCMDRead();                             // sin la palabra: solo recibimos, nunca transmitimos
  }

  if (DHTRead) DHTSensor(now);              // las mediciones siguen ocurriendo con normalidad...
  if (SendRadar) Radar(now);                // ...solo que se acumulan en la cola
  Heartbeat(now);
  if (now - lastOrbit >= intervalOrbita) { lastOrbit = now; datosOrbit(); }
}


// ---------- turnos ----------
void giveTurn(bool mine, unsigned long now){   // unico punto de cambio de turno
  myTurn   = mine;
  turnTime = now;                              // reinicia el reloj en cada cesion
}

void SATDownlink(){                            // con la palabra: manda TODO y entrega
  while(count > 0){
    LoRa.println(SatDataBuffer[0]);
    for (uint8_t i = 1; i < count; i++) SatDataBuffer[i - 1] = SatDataBuffer[i];   // corre abajo (FIFO)
    count--;
  }
  LoRa.println("0:EoT");                       // "ya termine, la palabra es tuya"
  giveTurn(false, millis());
}

void GCMDRead(){                               // sin la palabra: escucha comandos
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;                   // ignora el CR de un par CRLF
    if (c == '\n'){
      GCMD.trim();
      if (GCMD.length() > 0) GCMDProcessing(GCMD);
      GCMD = "";
    } else {
      GCMD += c;
    }
  }
}

void GCMDProcessing(const String &CMD){        // const ref: sin copia por comando
  Serial.print("[RX] ");                       // confirmacion: asi se ve que un comando llego
  Serial.println(CMD);

  String ID = CMD.substring(0,2);
  String payload = CMD.substring(2);

  if ((ID == "0:") && (payload == "EoT")) {    // antes era payload=="EoT" dentro de un && con ==
    giveTurn(true, millis());                  // ground termino -> nos toca hablar
    return;
  }

  // Comparamos el estado ANTES y DESPUES: asi 'llego pero no cambio nada'
  // se distingue de 'cambio algo' (y de 'no me lo mandaste').
  bool d0 = DHTRead, r0 = SendRadar, c0 = calcularEnSatelite;
  unsigned long i0 = intervalDHT;
  float limite0 = limiteTempMedia;
  bool reconocido = true;                        // el ID lo entiende este sketch?

  if (ID == "2:") {                            // DHT encendido/apagado + intervalo
    if      (payload == "i" || payload == "1") DHTRead = true;
    else if (payload == "p" || payload == "0") DHTRead = false;
    else reconocido = false;                    // '2:x' -> no era ni i/1/p/0
  }
  else if (ID == "7:") {                       // intervalo del DHT en ms
    int v = payload.toInt();
    if (v > 1000 && v < 10000) intervalDHT = v;
    else reconocido = false;                    // fuera de rango: ignorado a proposito
  }
  else if (ID == "6:") {                       // radar encendido/apagado
    if      (payload == "i" || payload == "1") SendRadar = true;
    else if (payload == "p" || payload == "0") SendRadar = false;
    else reconocido = false;
  }
  else if (ID == "4:") {                       // calcular la media en el satelite o no
    if      (payload == "i" || payload == "1") calcularEnSatelite = true;
    else if (payload == "p" || payload == "0") calcularEnSatelite = false;
    else reconocido = false;
  }
  else if (ID == "3:") {                       // limite de la media para la alarma
    limiteTempMedia = payload.toFloat();
  }
  else {
    reconocido = false;                         // ID que este sketch no interpreta
  }

  bool cambio = (d0 != DHTRead) || (r0 != SendRadar) || (c0 != calcularEnSatelite)
             || (i0 != intervalDHT) || (limite0 != limiteTempMedia);

  if (!reconocido) {                            // llego, pero nadie lo interpreto
    Serial.println("     -> payload no reconocido por este sketch (se ha ignorado)");
  }
  else if (!cambio) {
    // aqui cae un '2:0' con el DHT ya apagado: LLEGO BIEN, solo que no habia nada que cambiar
    Serial.println("     -> recibido OK, pero SIN CAMBIOS (ese valor ya estaba activo)");
  }
  else {                                        // si cambio algo, mostramos el estado resultante
    Serial.print("     -> DHTRead=");          Serial.print(DHTRead           ? "ON" : "OFF");
    Serial.print(" SendRadar=");               Serial.print(SendRadar         ? "ON" : "OFF");
    Serial.print(" calcularEnSatelite=");      Serial.print(calcularEnSatelite ? "ON" : "OFF");
    Serial.print(" intervalDHT=");             Serial.println(intervalDHT);
  }
}


// ---------- colas y sensores ----------
void SatDataQueue(const String &SensorData){   // unico camino hacia el enlace
  if ((SensorData.length() > 0) && (count < maxData)) {
    SatDataBuffer[count] = SensorData;         // si esta llena, se descarta lo nuevo
    count++;
  }
}

// El checksum se calcula SOLO sobre los datos, sin el prefijo de ID:
// asi el Receptor puede verificarlo despues de quitar "2:"/"6:"/... (igual que el codigo viejo).
void SatDataQueueID(const char *id, const String &datos){
  SatDataQueue(String(id) + datos + ";" + String(calcularChecksum(datos), DEC));
}

void DHTSensor(unsigned long now){
  if (now - lastDHT >= intervalDHT) {
    lastDHT = now;
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    if (!isnan(h) && !isnan(t)) {
      if ((h > 0) && (h < 100) && (t > -10) && (t < 60)) {
        SatDataQueueID("2:", String(t) + ";" + String(h));
        if (calcularEnSatelite) ProcesarMediaSatelite(t);
      } else {
        SatDataQueue("2:E");                   // fuera de rango: lo reportamos como error
      }
    } else {
      SatDataQueue("2:E");                     // lectura fallida
    }
  }
}

void Heartbeat(unsigned long now){
  if (now - LastHB >= intervalHB) {
    LastHB = now;
    SatDataQueue("1:");                        // heartbeat a traves de la cola, no por el cable
  }
}

void ProcesarMediaSatelite(float t) {          // media movil de las ultimas 10 muestras
  ultimos10Temp[indiceTemp] = t;
  indiceTemp = (indiceTemp + 1) % 10;
  if (totalTemperaturas < 10) totalTemperaturas++;

  if (totalTemperaturas == 10) {
    float suma = 0;
    for (int i = 0; i < 10; i++) suma += ultimos10Temp[i];
    float mediaActual = suma / 10.0;

    SatDataQueueID("5:", String(mediaActual));

    if (mediaActual > limiteTempMedia) {
      contadorMediasAltas++;
      if (contadorMediasAltas >= 3) alarmaMediaActiva = true;
    } else {
      contadorMediasAltas = 0;
      alarmaMediaActiva = false;
    }
  }
}

void Radar(unsigned long now) {
  if (now - LastRAD >= intervalRAD) {
    LastRAD = now;
    Angulo += Direccion;
    if (Angulo >= 180)     { Angulo = 180; Direccion = -1; }
    else if (Angulo <= 0)  { Angulo = 0;   Direccion = 1;  }
    EnviarRAD(Angulo);                         // encola, no transmite directamente
  }
}

void EnviarRAD(int angulo) {
  float dist = getDistancia();                 // ojo: pulseIn bloquea hasta ~25 ms maximo
  SatDataQueueID("6:", String(angulo) + ";" + String(dist));
}

float getDistancia() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long echo = pulseIn(echoPin, HIGH, 25000);   // limite duro: nunca se queda colgado
  if (echo == 0) return 0;
  return echo * 0.034 / 2;
}


// ---------- orbita ----------
float limpiarAngulo(float a){                  // mantiene el angulo entre -pi y pi
  a = fmod(a, 2.0*PI);
  if (a > PI) a -= 2.0 * PI;
  if (a < -PI) a += 2.0 * PI;
  return a;
}

float eqKeplerSolv(float M, float e){          // mates de la ecuacion de kepler por Newton-Raphson
  M = limpiarAngulo(M);
  float E = M + e * sin(M);
  for(int k = 0; k < 8; k++){
    E -= (E - e * sin(E) - M) / (1.0 - e * cos(E));
  }
  return E;
}

void calcOrbit(float t, float &x, float &y, float &z, float &r){
  float M = limpiarAngulo(N * t);
  float E = eqKeplerSolv(M, ECC);
  float nu = atan2(sqrt(1.0 - ECC*ECC) * sin(E), cos(E) - ECC);   // anomalía verdadera
  r = A * (1.0 - ECC * cos(E));

  float xo = r * cos(nu), yo = r * sin(nu);
  float x1 = xo * cos(ARG) - yo * sin(ARG);
  float y1 = xo * sin(ARG) + yo * cos(ARG);
  float y2 = y1 * cos(INC);
  float z2 = y1 * sin(INC);
  x = x1 * cos(RA) - y2 * sin(RA);
  y = x1 * sin(RA) + y2 * cos(RA);
  z = z2;
}

void datosOrbit(){
  float t = (millis() - epochMs) / 1000.0 * Escala_T;
  float x, y, z, r;
  calcOrbit(t, x, y, z, r);
  SatDataQueueID("8:", String(x) + ";" + String(y) + ";" + String(z));
}

byte calcularChecksum(const String &Frase){    // suma mod 256: mismo algoritmo que usa el Receptor
  unsigned int suma = 0;
  for (unsigned int i = 0; i < Frase.length(); i++) {
    suma += (unsigned char)Frase.charAt(i);
  }
  return (byte)(suma % 256);
}
