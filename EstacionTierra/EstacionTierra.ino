#include <SoftwareSerial.h>
// --- Ground station ---

SoftwareSerial LoRa(10,11);

unsigned long turnTime = 0;    
unsigned long lastRxMs = 0;    
bool myTurn = true;

const uint8_t maxCMD = 20;
uint8_t count = 0;

const unsigned long POLL_MS  = 500;
const unsigned long TURN_WATCHDOG = 2500;  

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

bool checksumOK(const String &line, String &body){
  int idx = line.lastIndexOf(';');                       
  if (idx < 0) return false;                             
  String chk = line.substring(idx + 1);
  if (chk.length() == 0 || chk.length() > 3) return false;   
  for (unsigned int i = 0; i < chk.length(); i++){
    if (!isDigit(chk.charAt(i))) return false;           
  }
  body = line.substring(0, idx);                         
  long val = chk.toInt();
  if (val > 255) return false;                          
  return calcularChecksum(body) == (byte)val;            
}

void SATDataProcessing(String line){
  String ID = line.substring(0,2);
  String payload = line.substring(2);                    
  lastRxMs = millis();               
  if (ID == "1:"){                    // heartbeat
    Serial.println(line);             
  } else if ((ID == "0:") && (payload == "EoT")) {
    giveTurn(true, millis());         
    Serial.println("MyTurn");
  } else if ((ID == "2:") && (payload == "E")) {         
    Serial.println(line);
  } else if ((ID == "2:") || (ID == "5:") || (ID == "6:") || (ID == "8:")) {   // data frames carry a checksum
    String body;
    if (checksumOK(line, body)) {
      Serial.println(line);                              
    } else {
      Serial.print("CHK ERR "); Serial.println(line);    // Debug: corrupted frame dropped
    }
  }
}

void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;
  lastRxMs = now;
}
byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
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
    unsigned long t = millis();
    if (t-lastRxMs >= TURN_WATCHDOG){
      SATUplink();
      LoRa.println("0:EoT");
      giveTurn(false,t);
      Serial.println("WDG");
    }
  }
}