#include <SoftwareSerial.h>
SoftwareSerial radio(11, 10); // (RX = D10, TX = D11)

#define MY_ID 1      // set to 1 or 2
#define PEER_ID 2    // the other board's ID

unsigned long lastSend = 0;
uint16_t seq = 0;
uint16_t pongs = 0;

void sendPing() {
  radio.print("PING "); radio.println(MY_ID);
  Serial.print("Sent PING "); Serial.println(MY_ID);
}

void setup() {
  Serial.begin(9600);
  radio.begin(9600);
  Serial.println("Ready");
  sendPing();
}

void loop() {
  while (radio.available()) {
    String s = radio.readStringUntil('\n');
    s.trim();
    if (s.length() == 0) continue;
    Serial.print("Rx: "); Serial.println(s);

    if (s.startsWith("PING ")) {
      // reply to the peer
      radio.print("PONG "); radio.println(MY_ID);
      Serial.println("Replied PONG (got a ping)");
    } else if (s.startsWith("PONG ")) {
      pongs++;
      Serial.print("Got PONG from peer - count: "); Serial.println(pongs);
    }
  }

  if (millis() - lastSend >= 2000) {
    lastSend = millis();
    sendPing();
  }
}