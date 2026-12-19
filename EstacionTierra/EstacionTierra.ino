#include <SoftwareSerial.h>

SoftwareSerial LoRa(10,11);

// Handshake
bool linkOk = false;
const unsigned long HANDSHAKE_TIMEOUT = 3000;

// Turn system
bool myTurn = true;
unsigned long turnStartMs = 0;
bool sentThisTurn = false;   // true once this turn's commands have been sent

// EoT-token recovery: armed when we transmit our 0:EoT. If the satellite's
// EoT does not show up within EOT_RETRY_MS, we resend our own token to
// restart the turn system (the SAT would otherwise wait forever for it).
const unsigned long EOT_RETRY_MS = 5000;
bool        awaitingEoT = false;  // true while our EoT is in flight
unsigned long eotSentMs = 0;      // millis() of our last EoT transmission
uint8_t     eotResends  = 0;      // resends issued for the current token


// GuiCMD
const uint8_t MAX_CMD = 10;
uint8_t ids[MAX_CMD];
uint16_t payloads[MAX_CMD];
uint8_t count = 0;

void setup() {
  Serial.begin(115200);        // debug output
  LoRa.begin(19200);           // match your LoRa's baud rate
  delay(100);

  // Serial.println(F("Sending PING..."));
  LoRa.println("PING");
  LoRa.flush();

  // wait for PONG
  unsigned long start = millis();
  String resp;
  while (millis() - start < HANDSHAKE_TIMEOUT) {
    while (LoRa.available()>0) {
      char c = LoRa.read();
      if (c == '\n') break;      // ignore newline, keep reading
      resp += c;
    }
    if (resp == "PONG") {
      // Serial.println(F("Link OK"));
      linkOk = true;
      turnStartMs = millis();    // our turn starts now
      return;                    // handshake done, continue in loop()
    }
    delay(5);
  }
  Serial.println(F("Handshake FAILED (no PONG)"));
  turnStartMs = millis();
}

void giveTurn() {
  myTurn       = false;
  sentThisTurn = false;          // next turn starts fresh
  LoRa.println("0:EoT");
  LoRa.flush();                  // make sure EoT actually goes out
  awaitingEoT  = true;           // start the recovery timer
  eotSentMs    = millis();
  // Serial.println(F("DEBUG; TX EoT"));
}

// What to do with a complete line received over the radio
void handleLine(char *line) {
  if (strcmp(line, "0:EoT") == 0) {
    myTurn      = true;
    turnStartMs = millis();
    awaitingEoT = false;         // SAT answered - recovery no longer needed
    eotResends  = 0;
    Serial.println(F("1:"));           // turn-received marker (was: "Got EoT - my turn")
  } else {
    Serial.println(line);
  }
}

// Heap-free line reader for incoming radio data
char    rxBuf[48];
uint8_t rxLen = 0;

void pollRadio() {
  while (LoRa.available()>0) {
    char c = LoRa.read();
    if (c == '\n' || c == '\r') {
      if (rxLen > 0) {           // complete line received
        rxBuf[rxLen] = '\0';
        handleLine(rxBuf);
        rxLen = 0;
      }
    } else if (rxLen < sizeof(rxBuf) - 1) {
      rxBuf[rxLen++] = c;
    }
    // lines longer than rxBuf are dropped
  }
}

// Send every queued command over the radio, then clear the buffer
void emptyBuffer() {
  if (count == 0) {
    // Serial.println(F("Buffer empty - nothing to send"));
    return;
  }

  // Serial.println(F("--- TX command buffer ---"));
  for (uint8_t i = 0; i < count; i++) {
    char line[12];               // fits "99:65535" + NUL
    snprintf(line, sizeof(line), "%u:%u",
             (unsigned)ids[i], (unsigned)payloads[i]);

    LoRa.println(line);
    LoRa.flush();                // wait until bytes are shifted out
    delay(10);                   // let the LoRa module finish the packet

    // Serial.print(F("TX slot "));
    // Serial.print(i);
    // Serial.print(F(": "));
    // Serial.println(line);
  }

  count = 0;                     // buffer is now empty
  // Serial.println(F("Buffer cleared"));
}

void readGuiCMD() {
  static uint8_t  id = 0;
  static uint16_t payload = 0;
  static bool     gotPayload = false;   // false = collecting ID, true = collecting payload

  while (Serial.available()) {
    char c = Serial.read();

    if (isdigit(c)) {
      // append digit to whichever field we're collecting
      if (gotPayload) payload  = payload  * 10 + (c - '0');
      else            id       = id       * 10 + (c - '0');
    }
    else if (c == ':') {
      gotPayload = true;               // ID is done, payload digits start now
    }
    else if (c == '\n' || c == '\r') {
      // end of line -> commit the command (if both fields were seen)
      if (gotPayload) {
        if (count < MAX_CMD) {
          ids[count]      = id;
          payloads[count] = payload;
          count++;
          // Serial.print(F("Stored slot "));
          // Serial.print(count - 1);
          // Serial.print(F("; "));
          // Serial.print(id); Serial.print(';'); Serial.println(payload);
        } else {
          Serial.println(F("Buffer full - command discarded"));
        }
      } else {
        Serial.println(F("Bad line format"));
      }
      id = 0; payload = 0; gotPayload = false;   // reset for next line
    }
  }
}

void loop() {
  if (!linkOk) return;

  readGuiCMD();                  // collect USB commands at any time

  if (myTurn) {
    // we own the channel:
    if (!sentThisTurn) {
      emptyBuffer();             // transmit the whole queue (and clear it)
      sentThisTurn = true;
    }

    if (millis() - turnStartMs >= 200) {
      giveTurn();
    }
  } else {
    pollRadio();                 // wait for "0:EoT" from the other station
    if (awaitingEoT && millis() - eotSentMs >= EOT_RETRY_MS) {
      eotResends++;
      Serial.print(F("EoT timeout - resending token (#"));
      Serial.print(eotResends);
      Serial.println(F(")"));
      giveTurn();                // re-sends 0:EoT and restarts the timer
    }
  }
}