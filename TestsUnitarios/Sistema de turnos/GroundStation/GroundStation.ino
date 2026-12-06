#include <SoftwareSerial.h>
// --- Ground station ---

SoftwareSerial LoRa(10,11);

unsigned long turnTime = 0;    // start of the CURRENT turn -- reset on EVERY change!
unsigned long lastRxMs = 0;    // last time a complete line arrived from the satellite
bool myTurn = true;

const uint8_t maxCMD = 20;
uint8_t count = 0;

const unsigned long POLL_MS  = 3000;  // idle: hand the floor to the satellite every 3 s
const unsigned long RETRY_MS = 2000;  // listening but total silence -> take the floor back

String GCMD;
String GCMDBuffer[maxCMD];
String SatData;

void setup() {
  Serial.begin(115200);
  LoRa.begin(9600);
  turnTime = millis();
  lastRxMs = turnTime;
}

void loop() {
  GUICMDRead();                       // pump GUI bytes at all times (never blocks)
  unsigned long now = millis();

  if (myTurn) {
    // We hold the floor: send everything queued, then hand over.
    if (count > 0 || now - turnTime >= POLL_MS) {
      SATUplink();                    // no-op when the queue is empty
      LoRa.println("0:EoT");          // "I'm done -- the floor is yours"
      giveTurn(false, now);           // <-- resets turnTime AND lastRxMs
    }
  } else {
    // Listening for satellite data. This is most of your time, by design.
    SATDownlink();
    if (millis() - lastRxMs >= RETRY_MS) giveTurn(true, millis());  // silence: re-poll
  }
}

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
  lastRxMs = millis();                // we just heard a complete line
  if (ID == "1:"){                    // heartbeat
    Serial.println(line);             
  } else if (ID == "2:") {            // sensor report
    Serial.print(ID);
    Serial.println(payload);
  } else if ((ID == "0:") && (payload == "EoT")) {   // was payload="EoT" -- an assignment!
    giveTurn(true, millis());         // satellite is done -> we have the floor again
    Serial.println("MyTurn");
  }
}

void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;
  lastRxMs = now;
}