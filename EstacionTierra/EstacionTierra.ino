#include <SoftwareSerial.h>
// --- Ground station ---

SoftwareSerial LoRa(10,11);

unsigned long turnTime = 0;    
unsigned long lastRxMs = 0;    
bool myTurn = true;

const uint8_t maxCMD = 20;
uint8_t count = 0;

const unsigned long POLL_MS  = 1000;  // idle: hand the floor to the satellite every 3 s

String GCMD;
String GCMDBuffer[maxCMD];
String SatData;

void GUICMDRead(){
  while(Serial.available() > 0){
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n'){
      GCMD.trim();
      if (GCMD.length() > 0 && count < maxCMD) GCMDBuffer[count++] = GCMD;
      GCMD = "";
    } else {
      GCMD += c;
    }
  }
}

void SATUplink(){
  while(count > 0){
    LoRa.println(GCMDBuffer[0]);
    for (uint8_t i = 1; i < count; i++) GCMDBuffer[i - 1] = GCMDBuffer[i];
    count--;
  }
}

void SATDownlink(){
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;
    if (c == '\n'){
      SatData.trim();
      if(SatData.length() > 0) SATDataProcessing(SatData);
      SatData = "";
    } else {
      SatData += c;
    }
  }
}

void SATDataProcessing(String line){
  String ID = line.substring(0,2);
  String payload = line.substring(2);
  lastRxMs = millis();               
  if (ID == "1:"){                    // heartbeat
    Serial.println(line);             
  } else if (ID == "2:") {           
    Serial.print(ID);
    Serial.println(payload);
  } else if (ID == "6:"){
    Serial.print(ID);
    Serial.println(payload);
  } else if (ID == "8:"){
    Serial.print(ID);
    Serial.println(payload);
  }
  else if ((ID == "0:") && (payload == "EoT")) {   
    giveTurn(true, millis());         
    Serial.println("MyTurn");
  }
}

void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;
  lastRxMs = now;
}

void setup() {
  Serial.begin(115200);
  LoRa.begin(9600);
  turnTime = millis();
  lastRxMs = turnTime;
}

void loop() {
  GUICMDRead();                       
  unsigned long now = millis();
  if (myTurn) {
    if (count > 0 || now - turnTime >= POLL_MS) {
      SATUplink();                    
      LoRa.println("0:EoT");          
      giveTurn(false, now);
    }
  } else {
    // Listen
    SATDownlink();
  }
}
