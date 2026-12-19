#include <SoftwareSerial.h>
#include <DHT.h>
// --- Satelite ---

#define DHTTYPE DHT11
#define DHTPIN 2

SoftwareSerial LoRa(10,11);

//HB
const unsigned long HBInterval = 3000;
unsigned long LastHB = 0;
//DHT
unsigned long DHTInterval = 2000;
unsigned long LastDHT = 0;
bool DHTRead = false;
float ultimos10Temp[10];
float limiteTempMedia = 30.0;
int indiceTemp = 0;
int totalTemperaturas = 0;
bool calcularEnSatelite = false;
int contadorMediasAltas = 0;
bool alarmaMediaActiva = false;
//HCSR04 -- Ultrasonido
const int TrigPin = 6;
const int EchoPin = 5;
unsigned long RADInterval = 1000;
unsigned long LastRAD = 0;
bool RADAR = false;
int Angulo = 0;
int Direccion = 0;
// Orbita
#define DEG2GRAD (PI / 180.0)
const float MU = 398600.4418, RT = 6371.0, A = 6790.0, ECC = 0.0;
const float INC = 97.0 * DEG2GRAD, RA = 30 * DEG2GRAD, ARG = 10 * DEG2GRAD;
const float N = sqrt(MU / (A * A * A));
const float Escala_T = 30;
unsigned long epochMs = 0;
const unsigned long ORBInterval = 5000;
unsigned long LastOrbit = 0;
bool Orbita = false;
// Turn System
unsigned long turnTime = 0;   
bool myTurn = false;

const uint8_t maxData = 20;          // 20 * MSG_LEN = 720 bytes of static RAM
const uint8_t MSG_LEN = 36;          
uint8_t count = 0;
uint8_t head = 0;                    
const unsigned long TURN_TIMEOUT = 1000;

String GCMD;
char SatDataBuffer[maxData][MSG_LEN];   
String SatData;

DHT dht(DHTPIN,DHTTYPE);

// Funciones principales
void GCMDRead(){
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;
    if (c == '\n'){
      GCMD.trim();
      if (GCMD.length() > 0) GCMDProcessing(GCMD);   
      GCMD = "";
    } else {
      GCMD += c;
    }
  }
}

void GCMDProcessing(const String &CMD){  
  String ID = CMD.substring(0,2);
  String payload = CMD.substring(2);
  Serial.print("RX "); Serial.println(CMD);   // Debug
  if ((ID == "0:") && (payload == "EoT")){
    giveTurn(true, millis());         
  } else if (ID == "2:") {
    if (payload == "1") DHTRead = true;
    else if (payload == "0") DHTRead = false;
    else if ((payload.toInt() >= 2000) && (payload.toInt() <= 10000)) DHTInterval = payload.toInt();
  } else if (ID == "3:"){
    limiteTempMedia = payload.toFloat();   
  } else if (ID == "4:"){
    if (payload == "1") calcularEnSatelite = true;
    else if (payload == "0") calcularEnSatelite = false;
  }
  else if (ID == "6:"){
    if (payload == "1") RADAR = true;
    else if (payload == "0") RADAR = false;
    else if ((payload.toInt() >= 200) && (payload.toInt() <= 5000)) RADInterval = payload.toInt();
  } else if (ID == "8:"){
    if (payload == "1") Orbita = true;
    else if (payload == "0") Orbita = false;
  }
}

void SATDownlink(){
  unsigned long start = millis();
  uint8_t sent = 0;
  while(count > 0){
    LoRa.println(SatDataBuffer[head]);           // pop = just advance the index
    head = (head + 1) % maxData;
    count--;
    sent++;
    if (millis()-start >= TURN_TIMEOUT) break;
  }
}
void DHTSensor(){
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)){
    if (((h > 0)&&(h<100))&&((t>-10)&&(t<60))){
      String mensaje = "2:" + String(t) + ";" + String(h);
      byte checksum = calcularChecksum(mensaje);
      String mensajeCheck = mensaje + ";" + checksum;
      SatDataQueue(mensajeCheck);
      if (calcularEnSatelite){
        ProcesarMediaSatelite(t);
      }
    } else {
      SatDataQueue("2:E");     
    }
  } else {
    SatDataQueue("2:E");
  }
}
void ProcesarMediaSatelite(float t) {
    ultimos10Temp[indiceTemp] = t;
    indiceTemp = (indiceTemp + 1) % 10;
    if (totalTemperaturas < 10) {
        totalTemperaturas++;
    }

    if (totalTemperaturas == 10) {
        float suma = 0;
        for (int i = 0; i < 10; i++) {
            suma += ultimos10Temp[i];
        }
        float mediaActual = suma / 10.0;
        String mensaje = "5:" + String(mediaActual);   
        byte checksum = calcularChecksum(mensaje);
        SatDataQueue(mensaje + ";" + checksum);        

        if (mediaActual > limiteTempMedia) {
            contadorMediasAltas++;
            if (contadorMediasAltas >= 3) {
                alarmaMediaActiva = true;

            }
        } else {
            contadorMediasAltas = 0;
            alarmaMediaActiva = false;
        }
    }
}
void EnviarRAD(int angulo) {
  digitalWrite(TrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(TrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(TrigPin, LOW);

  long echo = pulseIn(EchoPin, HIGH, 30000UL);   // 30 ms timeout (~5 m). Default is 1 s, which froze the whole loop

  float dist = echo * 0.034 / 2;
  String mensaje = "6:" + String(angulo) + ";" + String(dist);
  byte checksum = calcularChecksum(mensaje);
  String mensajeCheck = mensaje + ";" + checksum;
  SatDataQueue(mensajeCheck);
  //Serial.println("Send RADAR"); // Debug
}
void Radar() {
    Angulo += Direccion;

    if (Angulo >= 180) {
      Angulo = 180;
      Direccion = -1;
    } else if (Angulo <= 0) {
      Angulo = 0;
      Direccion = 1;
    }

    //myServo.write(Angulo);
    EnviarRAD(Angulo);
}
void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;                   
}
void SatDataQueue(const String &SensorData){
  Serial.println(SensorData); // Debug
  if (SensorData.length() == 0 || SensorData.length() >= MSG_LEN) return;   
  if (count < maxData){
    SensorData.toCharArray(SatDataBuffer[(head + count) % maxData], MSG_LEN);
    count++;
  }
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
  float nu = atan2(sqrt(1.0 - ECC*ECC) * sin(E), cos(E) - ECC);   // true anomaly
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
  String mensaje = "8:" + String(x) + ";" + String(y) + ";" + String(z);
  byte checksum = calcularChecksum(mensaje);
  String mensajeCheck = mensaje + ";" + checksum; 
  SatDataQueue(mensajeCheck);   
}

byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
}
// Boot del Arduino
void setup() {
  Serial.begin(115200);               // Debugger
  LoRa.begin(9600);
  dht.begin();
  pinMode(TrigPin, OUTPUT);           
  pinMode(EchoPin, INPUT);            
  digitalWrite(TrigPin, LOW);
  turnTime = millis();
  LastHB   = millis();
  LastDHT  = millis();
}
void loop() {
  unsigned long loopStart = millis();

  if (!myTurn) GCMDRead();            
  if (myTurn) {                       
    SATDownlink();                    // Limpiar cola 
    LoRa.println("0:EoT");            // Handover
    giveTurn(false, millis());
  }

  if ((Orbita)&&(millis()-LastOrbit >= ORBInterval)){
    LastOrbit = millis();
    datosOrbit();
  }
  if ((DHTRead)&&(millis() - LastDHT >= DHTInterval)){
    LastDHT = millis();
    DHTSensor();
  }
  if ((RADAR)&&(millis() - LastRAD >= RADInterval)){
    LastRAD = millis();
    Radar();
  }
  if (millis() - LastHB >= HBInterval){
    SatDataQueue("1:");
    LastHB = millis();
  }
}
