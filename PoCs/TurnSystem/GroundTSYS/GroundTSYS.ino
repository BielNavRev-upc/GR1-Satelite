#include <SoftwareSerial.h>

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;

SoftwareSerial LoRa(10, 11);

void setup() {
  Serial.begin(111520);        // debug output
  LoRa.begin(19200);         // match your LoRa's baud rate
  delay(100);

  Serial.println(F("Sending PING..."));
  LoRa.print("PING");
  LoRa.flush();

  // wait for PONG
  unsigned long start = millis();
  String resp;
  while (millis() - start < HANDSHAKE_TIMEOUT_MS) {
    while (LoRa.available()) {
      char c = LoRa.read();
      if (c == '\n') break;      // ignore newline, keep reading
      resp += c;
    }
    if (resp == "PONG") {
      Serial.println(F("Link OK: got PONG"));
      return;                    // handshake done, continue in loop()
    }
    delay(5);
  }
  Serial.println(F("Handshake FAILED (no PONG)"));
}

void loop() {

}