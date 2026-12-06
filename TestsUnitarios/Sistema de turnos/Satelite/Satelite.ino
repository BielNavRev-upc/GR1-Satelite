#include <SoftwareSerial.h>
#include <DHT.h>
// --- Satelite ---

#define DHTTYPE DHT11
#define DHTPIN 2

SoftwareSerial LoRa(10,11);

//HB
const unsigned long HBInterval = 3000;
unsigned long lastHB = 0;
//DHT
unsigned long DHTInterval = 2000;
unsigned long lastDHT = 0;
bool DHTRead = false;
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

void GCMDProcessing(const String &CMD){   // const ref: zero heap churn per command
  String ID = CMD.substring(0,2);
  String payload = CMD.substring(2);
  Serial.print("RX "); Serial.println(CMD);   // single debug line instead of three
  if ((ID == "0:") && (payload == "EoT")){
    giveTurn(true, millis());          // ground is done -> we get the floor
  } else if (ID == "2:") {
    if (payload == "1") DHTRead = true;
    else if (payload == "0") DHTRead = false;
    else if ((payload.toInt() > 1000) && (payload.toInt() < 10000)) DHTInterval = payload.toInt();
  }
}

void SATDownlink(){
  while(count > 0){
    LoRa.println(SatDataBuffer[0]);
    for (uint8_t i = 1; i < count; i++) SatDataBuffer[i - 1] = SatDataBuffer[i];
    count--;
  }
}

void SatDataQueue(String SensorData){
  if((SensorData.length()>0)&&(count<maxData)){
    SatDataBuffer[count] = SensorData;
    count++;
  }
}

void DHTSensor(){
  if (millis() - lastDHT >= DHTInterval) {
    lastDHT = millis();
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
}

void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;                   // reset the clock on every handover
}
// Boot del Arduino
void setup() {
  Serial.begin(115200);               // Debugger
  LoRa.begin(9600);
  dht.begin();
  turnTime = millis();
  lastHB   = millis();                // (original never initialised these)
  lastDHT  = millis();
}

void loop() {
  unsigned long now = millis();

  if (myTurn) {
    SATDownlink();                    // blast everything queued
    LoRa.println("0:EoT");            // nothing left -> return the floor to ground
    giveTurn(false, now);
  } else {
    GCMDRead();                  
  }

  if(DHTRead) DHTSensor();

  if (millis() - lastHB >= HBInterval){
    SatDataQueue("1:");
    lastHB = millis();        
  }
}