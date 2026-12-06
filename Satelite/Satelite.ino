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
//HCSR04 -- Ultrasonido
const int TrigPin = 6;
const int EchoPin = 5;
unsigned long RADInterval = 500;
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

const uint8_t maxData = 40;
uint8_t count = 0;

String GCMD;
String SatDataBuffer[maxData];
String SatData;

DHT dht(DHTPIN,DHTTYPE);

// Funciones principales
void GCMDRead(){
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;
    if (c == '\n'){
      GCMD.trim();
      if (GCMD.length() > 0) GCMDProcessing(GCMD);   // no extra String copy needed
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
    else if ((payload.toInt() > 1000) && (payload.toInt() < 10000)) DHTInterval = payload.toInt();
  } else if (ID == "6:"){
    if (payload == "1") RADAR = true;
    else if (payload == "0") RADAR = false;
  } else if (ID == "8:"){
    if (payload == "1") Orbita = true;
    else if (payload == "0") Orbita = false;
  }
}

void SATDownlink(){
  while(count > 0){
    LoRa.println(SatDataBuffer[0]);
    for (uint8_t i = 1; i < count; i++) SatDataBuffer[i - 1] = SatDataBuffer[i];
    count--;
  }
}
void DHTSensor(){
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)){
    if (((h > 0)&&(h<100))&&((t>-10)&&(t<60))){
      String mensaje = "2:" + String(t) + ";" + String(h);
      SatDataQueue(mensaje);
    } else {
      SatDataQueue("2:E");     
    }
  } else {
    SatDataQueue("2:E");
  }
}
float getDistancia() {
  digitalWrite(TrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(TrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(TrigPin, LOW);

  long echo = pulseIn(EchoPin, HIGH, 25000);

  if (echo == 0) {
    return 0;
  }
  return echo * 0.034 / 2;
}
void EnviarRAD(int angulo) {
  float dist = getDistancia();
  String mensaje = String(angulo)+";"+String(dist);
  //byte checksum = calcularChecksum(mensaje);
  SatDataQueue(mensaje);
  //Serial.println("Send RADAR"); // Debug
}
void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;                   // reset the clock on every handover
}
void SatDataQueue(String SensorData){
  if((SensorData.length()>0)&&(count<maxData)){
    SatDataBuffer[count] = SensorData;
    count++;
  }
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
  String mensaje = "8:" + String(x) + ";" + String(y) + ";" + String(z); 
  SatDataQueue(mensaje);
}
// Boot del Arduino
void setup() {
  Serial.begin(115200);               // Debugger
  LoRa.begin(9600);
  dht.begin();
  turnTime = millis();
  LastHB   = millis();
  LastDHT  = millis();
}
void loop() {
  unsigned long now = millis();

  if (myTurn) {
    SATDownlink();                    // Limpiar cola
    LoRa.println("0:EoT");            // Handover
    giveTurn(false, now);
  } else {
    GCMDRead();                  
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