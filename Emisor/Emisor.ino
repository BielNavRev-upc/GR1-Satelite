#include <SoftwareSerial.h>
//#include <Servo.h>
#include <DHT.h>

// Conversor de grados a radianes
#define DEG2GRAD (PI / 180.0)

// Definir pines
const int trigPin = 6;
const int echoPin = 5;
const int servoPin = 3;
const int DHTPin = 2;

// Intervalos
<<<<<<< HEAD
const unsigned long intervalRAD = 3000; // 50ms cada paso de angulo del servo
const unsigned long intervalHB = 6000; // Heartbeat cada 3s
const unsigned long intervalOrbita = 10000; // Time in milliseconds between each orbit simulation update
unsigned long intervalDHT = 4000; // Intervalo modificable del DHT
=======
const unsigned long intervalRAD = 1000; // 50ms cada paso de angulo del servo
const unsigned long intervalHB = 3000; // Heartbeat cada 3s
const unsigned long intervalOrbita = 2500; // Time in milliseconds between each orbit simulation update
unsigned long intervalDHT = 2000; // Intervalo modificable del DHT
>>>>>>> origin/master

// Variables de contadores
unsigned long LastRAD = 0;
unsigned long LastHB = 0;
unsigned long LastDHT = 0;
unsigned long lastOrbit = 0;
unsigned long epochMs = 0;

// Calculo orbital
const float MU = 398600.4418; // Parametro gravitacional de la tierra [km^3/s^2]
const float RT = 6371.0; // Radio tierra [km]
// COEs
const float A = 6790.0; // Semi eje mayor, altitud = A - RT
const float ECC = 0.0; // Eccentricidad
const float INC = 97.0 * DEG2GRAD; // Inclinacion
const float RA = 30 * DEG2GRAD; // RAAN
const float ARG = 10 * DEG2GRAD; // Argumento de periapside

const float N = sqrt(MU / (A*A*A)); // sale de las leyes de kepler

const float Escala_T = 30;


// Variables del servo
int Angulo = 0;
int Direccion = 1;
//Servo myServo;

// Variables bool globales
bool SendRadar = false;
bool SendDHT = false;
bool calcularEnSatelite = false;

// Medias
float ultimos10Temp[10];
float limiteTempMedia;
int indiceTemp = 0;
int totalTemperaturas = 0;

int contadorMediasAltas = 0;
bool alarmaMediaActiva = false;

SoftwareSerial mySerial(10,11);

DHT dht(DHTPin,DHT11);

void setup() {
  mySerial.begin(9600);
<<<<<<< HEAD
  Serial.begin(19200); // debugger
=======
>>>>>>> origin/master

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  //myServo.attach(servoPin);
  //myServo.write(Angulo);
  dht.begin();

  epochMs = millis();
}

void loop() {
  unsigned long Now = millis();
  SatComm();
  Heartbeat(Now);
  if (SendDHT){
    EnviarDHT(Now);
  }
  if (SendRadar){
    Radar(Now);
  }
  if (Now - lastOrbit >= intervalOrbita){
    lastOrbit = Now;
    datosOrbit(Now);
<<<<<<< HEAD
    Serial.println("EnviarOrb Call");
=======
>>>>>>> origin/master
  }
}
void SatComm(){
  if (mySerial.available() > 0) {
    String cmd = mySerial.readStringUntil('\n');
    cmd.trim();
<<<<<<< HEAD
    Serial.print(cmd);
    Serial.println(": CMD");
=======
>>>>>>> origin/master
    if (cmd.length() >= 3) {
        char id = cmd.charAt(0);       // First char (2 or 6)
        if (id == '2') {
            char accion = cmd.charAt(2);
            if (accion == 'i') SendDHT = true;
            else if (accion == 'p') SendDHT = false;
<<<<<<< HEAD
            Serial.println("Recibo ID 2");
=======
>>>>>>> origin/master
        }
        else if (id == '3') limiteTempMedia = cmd.substring(2).toFloat();
        if(id == '4'){
            char accion = cmd.charAt(2);
            Serial.println("Recibo ID 4");
            if (accion == '1'){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
                calcularEnSatelite = true;
            } else if (accion == '0'){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
                calcularEnSatelite = false;
            }
        }
        else if (id == '6') {
            char accion = cmd.charAt(2);
            Serial.println("Recibo ID 6");
            if (accion == 'i') SendRadar = true;
            else if (accion == 'p') SendRadar = false;
        }
        else if (id == '7'){
            intervalDHT = cmd.substring(2).toInt();
            Serial.println("Recibo ID 7");
        }
    }
  }
}
// Funciones del DHT
void EnviarDHT(unsigned long Now){
    if (Now - LastDHT >= intervalDHT) {
        Serial.print("DHT Call");
        LastDHT = Now;
        float h = dht.readHumidity();
        float t = dht.readTemperature();
        if (!isnan(h) && !isnan(t)){
            String mensaje = String(t)+";"+String(h);
            byte checksum = calcularChecksum(mensaje);

            mySerial.print("2:");
            mySerial.print(mensaje);
            mySerial.print(";");
            mySerial.println(checksum);
            if (calcularEnSatelite){
                ProcesarMediaSatelite(t);
            }
        } else {
          byte checksum = calcularChecksum("E");
          mySerial.print("2:");
          mySerial.print("E");
          mySerial.print(";");
          mySerial.println(checksum);
        }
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
        String mensaje = String(mediaActual);
        byte checksum = calcularChecksum(mensaje);

        mySerial.print("5:");
        mySerial.print(mensaje);
        mySerial.print(";");
        mySerial.println(checksum);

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

// Funciones del Radar
void Radar(unsigned long Now) {
    if (Now - LastRAD >= intervalRAD) {
        LastRAD = Now;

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
}

void Heartbeat(unsigned long Now) {
  if (Now - LastHB >= intervalHB) {
    LastHB = Now;
    mySerial.println("1:");
  }
}

void EnviarRAD(int angulo) {
  float dist = getDistancia();
  String mensaje = String(angulo)+";"+String(dist);
  byte checksum = calcularChecksum(mensaje);
  mySerial.print("6:");
  mySerial.print(mensaje);
  mySerial.print(";");
  mySerial.println(checksum);
<<<<<<< HEAD
  Serial.println("Send RADAR");
=======
>>>>>>> origin/master
}

float getDistancia() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long echo = pulseIn(echoPin, HIGH, 25000);

  if (echo == 0) {
    return 0;
  }
  return echo * 0.034 / 2;
}

float limpiarAngulo(float a){ // mantiene el angulo entre -2pi y 2pi para el calculo del seno
  a = fmod(a, 2.0*PI); // % pero con floats
  if (a > PI) a -= 2.0 * PI;
  if (a < -PI) a += 2.0 * PI;
  return a;
}

float eqKeplerSolv(float M, float e){ // mates de la eq de kepler
  M = limpiarAngulo(M);
  float E = M + e * sin(M);
  for(int k=0;k<8;k++){
    E -= (E - e * sin(E) - M)/(1.0 -e * cos(E));
  }
  return E;
}

void calcOrbit(float t, float& x, float& y, float& z, float& r){
  float M = limpiarAngulo(N * t);
  float E = eqKeplerSolv(M, ECC);
  float nu = atan2(sqrt(1.0 - ECC * ECC)* sin(E), cos(E)-ECC); // True anomaly
  r = A * (1.0 - ECC * cos(E));

  float xo = r * cos(nu), yo = r *sin(nu);
  float x1 = xo * cos(ARG) - yo * sin(ARG);
  float y1 = xo * sin(ARG) + yo * cos(ARG);
  float y2 = y1 * cos(INC);
  float z2 = y1 * sin(INC);
  x = x1 * cos(RA) - y2 * sin(RA);
  y = x1 * sin(RA) + y2 * cos(RA);
  z = z2;
}

void datosOrbit(unsigned long Now){
  if (Now < epochMs) epochMs = Now;
  float t = (Now - epochMs) / 1000.0 * Escala_T;
  float x, y, z, r;
  calcOrbit(t,x,y,z,r);
<<<<<<< HEAD
  String mensaje = String(x)+";"+String(y)+";"+String(z);
=======
  String mensaje = String(t)+";"+String(x)+";"+String(y)+";"+String(z)+";"+String(r);
>>>>>>> origin/master
  byte checksum = calcularChecksum(mensaje);
  mySerial.print("8:");
  mySerial.print(mensaje);
  mySerial.print(";");
  mySerial.println(checksum);
<<<<<<< HEAD
  Serial.println("Orbit send");
=======
>>>>>>> origin/master
}
byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
}
