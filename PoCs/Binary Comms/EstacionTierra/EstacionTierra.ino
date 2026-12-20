#include <SoftwareSerial.h>
#include "protocol.h"

SoftwareSerial LoRa(10, 11);

// Handshake
bool linkOk = false;
const unsigned long HANDSHAKE_TIMEOUT = 3000;

// Turn system
bool myTurn = true;
unsigned long turnStartMs = 0;
bool sentThisTurn = false;   // true once this turn's commands have been sent

// EoT-token recovery
const unsigned long EOT_RETRY_MS = 5000;
bool        awaitingEoT = false;  // true while our EoT is in flight
unsigned long eotSentMs = 0;      // millis() of our last EoT transmission
uint8_t     eotResends = 0;       // resends issued for the current token

// Gui CMD Buffer (Ground -> SAT is STILL TEXT in this PoC)
const uint8_t MAX_CMD = 10;
uint8_t ids[MAX_CMD];
uint16_t payloads[MAX_CMD];
uint8_t count = 0;

// ---------------- Binary receiver (SAT -> Ground) ----------------
// The SAT now sends pure binary: [ID][payload...][checksum].
// Because binary payloads can contain any byte (including '\n' or digits),
// we can NOT use the old line-based reader here. Instead we run a tiny
// state machine: WAIT_ID -> WAIT_PAYLOAD (xN) -> WAIT_CHECKSUM.
enum RxState { RX_WAIT_ID, RX_WAIT_PAYLOAD, RX_WAIT_CHECKSUM };

RxState     rxState = RX_WAIT_ID;
uint8_t     rxId = 0;             // ID byte of the record being received
uint8_t     rxExpected = 0;       // payload bytes still expected
uint8_t     rxPayload[REC_DHT_LEN]; // payload accumulator (biggest record)
uint8_t     rxPayloadLen = 0;     // payload bytes collected so far
uint8_t     rxChecksum = 0;       // running sum of the payload bytes
unsigned long lastRxMs = 0;       // millis() of the last received byte
const unsigned long RX_GAP_TIMEOUT_MS = 500;  // silence mid-record -> resync

// Checksum over a text record (same algorithm the SAT/GUI always used),
// so the re-emitted text line carries the identical checksum the GUI expects.
uint8_t textChecksum(const char *s) {
  uint8_t sum = 0;
  for (uint8_t i = 0; s[i] != '\0'; i++) sum += (uint8_t)s[i];
  return sum;
}

void giveTurn() {
  myTurn       = false;
  sentThisTurn = false;          // next turn starts fresh
  LoRa.println("0:EoT");         // Ground -> SAT is still TEXT in this PoC
  LoRa.flush();                  // make sure EoT actually goes out
  awaitingEoT  = true;           // start the recovery timer
  eotSentMs    = millis();
  // Serial.println(F("DEBUG; TX EoT"));
}

// ---------------- Record dispatch (after a valid checksum) ----------------
void handleRecord(uint8_t id) {
  if (id == REC_ID_EOT) {
    // Binary turn token from the SAT
    myTurn      = true;
    turnStartMs = millis();
    awaitingEoT = false;         // SAT answered - recovery no longer needed
    eotResends  = 0;
    Serial.println(F("1:"));     // turn-received marker
  }
  else if (id == REC_ID_DHT) {
    if (rxPayload[0] == DHT_STATUS_OK) {
      // Rebuild the little-endian values: [temp_lo][temp_hi][humi_lo][humi_hi]
      int16_t  tScaled = (int16_t)(rxPayload[1] | (rxPayload[2] << 8));
      uint16_t hScaled = (uint16_t)(rxPayload[3] | (rxPayload[4] << 8));

      // Re-encode as the classic text record "2:t;h;checksum" so the GUI
      // keeps parsing exactly what it always parsed. No GUI changes needed.
      char tBuf[8], hBuf[8];
      dtostrf(tScaled / 10.0f, 0, 1, tBuf);
      dtostrf(hScaled / 10.0f, 0, 1, hBuf);

      char line[24];
      snprintf(line, sizeof(line), "2:%s;%s", tBuf, hBuf);
      uint8_t cs = textChecksum(line);
      size_t len = strlen(line);
      snprintf(line + len, sizeof(line) - len, ";%u", cs);

      Serial.println(line);      // relay to the PC / GUI
    } else {
      Serial.println(F("2:E"));  // read failed or out of range, same as before
    }
  }
  // Unknown IDs are ignored (the state machine already resynced on them)
}

// ---------------- Binary radio reader (replaces the old text pollRadio) ----------------
void pollRadio() {
  while (LoRa.available() > 0) {
    uint8_t b = (uint8_t)LoRa.read();
    lastRxMs = millis();

    switch (rxState) {
      case RX_WAIT_ID:
        // First byte of a record = its ID. The ID alone tells us how many
        // payload bytes follow (fixed-length records, option A).
        rxId = b;
        rxPayloadLen = 0;
        rxChecksum = 0;
        if (rxId == REC_ID_EOT) {
          rxExpected = 0;                    // token: no payload
          rxState = RX_WAIT_CHECKSUM;
        } else if (rxId == REC_ID_DHT) {
          rxExpected = REC_DHT_LEN;
          rxState = RX_WAIT_PAYLOAD;
        }
        // Unknown ID -> stay in RX_WAIT_ID and treat the NEXT byte as a
        // new ID candidate (this is our resync behaviour).
        break;

      case RX_WAIT_PAYLOAD:
        rxPayload[rxPayloadLen++] = b;
        rxChecksum += b;                     // running checksum while collecting
        if (rxPayloadLen >= rxExpected) {
          rxState = RX_WAIT_CHECKSUM;
        }
        break;

      case RX_WAIT_CHECKSUM:
        if (b == rxChecksum) {
          handleRecord(rxId);                // record is intact -> dispatch
        } else {
          Serial.println(F("RX checksum fail - record dropped"));
        }
        rxState = RX_WAIT_ID;                // ready for the next record
        break;
    }
  }

  // If bytes stop arriving mid-record (radio glitch), drop the partial
  // record and resync. Without this, one lost byte would desync forever.
  if (rxState != RX_WAIT_ID && millis() - lastRxMs > RX_GAP_TIMEOUT_MS) {
    Serial.println(F("RX gap timeout - dropping partial record"));
    rxState = RX_WAIT_ID;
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
          // Debugging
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
    while (LoRa.available() > 0) {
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
    pollRadio();                 // binary state machine: wait for SAT records

    // Recovery: if the SAT's EoT never arrived, resend our token so the SAT
    // (stuck waiting for it) takes the turn again.
    if (awaitingEoT && millis() - eotSentMs >= EOT_RETRY_MS) {
      eotResends++;
      Serial.print(F("EoT timeout - resending token (#"));
      Serial.print(eotResends);
      Serial.println(F(")"));
      giveTurn();                // re-sends 0:EoT and restarts the timer
    }
  }
}
