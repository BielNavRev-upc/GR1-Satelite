#include <SoftwareSerial.h>

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;  // how long to wait for a PING

SoftwareSerial LoRa(10, 11);

void setup() {
  Serial.begin(111520);
  LoRa.begin(19200);
  delay(100);

  Serial.println(F("Waiting for PING..."));
  unsigned long start = millis();
  String msg;
  while (millis() - start < HANDSHAKE_TIMEOUT_MS) {
    while (LoRa.available()) {
      char c = LoRa.read();
      if (c == '\n') break;
      msg += c;
    }
    if (msg == "PING") {
      Serial.println(F("Got PING, sending PONG"));
      LoRa.print("PONG");
      LoRa.flush();
      break;                     // handshake done
    }
    delay(5);
  }
}

void loop() {
  // Handshake done — put the rest of your sketch here.
}