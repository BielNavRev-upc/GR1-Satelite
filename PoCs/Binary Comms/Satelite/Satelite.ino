#include <SoftwareSerial.h>
#include <DHT.h>
#include "protocol.h"

SoftwareSerial LoRa(10, 11); // RX 10 TX 11

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;  // how long to wait for a PING
const unsigned long TURN_SAFETY_MS = 800;
const unsigned long RX_GAP_TIMEOUT_MS = 500;      // gap after last byte -> line ended
const unsigned long EOT_RETRY_MS = 5000;          // resend our EoT if Ground's EoT never arrives

// ---------------- DHT (the only producer in this PoC) ----------------
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

bool DHTState = false;            // ID 2 (text command 2:1 / 2:0 from Ground)
unsigned long DHTInterval = 2000; // DHT poll freq in ms
unsigned long LastDHT = 0;

// ---------------- Turn system ----------------
bool myTurn = false;              // Ground starts with the turn, so we wait
unsigned long lastRxMs = 0;       // millis() of the last received byte
unsigned long turnStartMs = 0;

// EoT-token recovery
bool          awaitingEoT = false; // true while our EoT is in flight
unsigned long eotSentMs = 0;       // millis() of our last EoT transmission
uint8_t       eotResends = 0;      // resends issued for the current token

// ---------------- Text line reader (Ground -> SAT is STILL TEXT in this PoC) ----------------
char    rxBuf[24];
uint8_t rxLen = 0;

// ---------------- Binary ring buffer ----------------
// Each slot holds one FULL record exactly as it will go on the air:
// [ID][payload...][checksum]. REC_DHT_TOTAL is the largest record for now.
const uint8_t RING_SIZE = 16;
uint8_t ringBuf[RING_SIZE][REC_DHT_TOTAL];
uint8_t ringLen[RING_SIZE];
uint8_t ringHead = 0;
uint8_t ringTail = 0;
uint8_t ringCount = 0;

// Stores a complete binary record. Returns false if the ring is full.
bool ringPush(const uint8_t *rec, uint8_t len) {
  if (len > REC_DHT_TOTAL) return false;
  if (ringCount >= RING_SIZE) {
    Serial.println(F("RING FULL - record discarded"));
    return false;
  }
  memcpy(ringBuf[ringHead], rec, len);
  ringLen[ringHead] = len;
  ringHead = (ringHead + 1) & (RING_SIZE - 1);
  ringCount++;
  return true;
}

// Copies the oldest record into buf and returns its length; false if empty.
uint8_t ringPop(uint8_t *buf) {
  if (ringCount == 0) return 0;
  uint8_t len = ringLen[ringTail];
  memcpy(buf, ringBuf[ringTail], len);
  ringTail = (ringTail + 1) & (RING_SIZE - 1);
  ringCount--;
  return len;
}

// Checksum: sum of the payload bytes, mod 256. Same algorithm as the old
// text calculateChecksum(), now computed over raw bytes instead of chars.
uint8_t payloadChecksum(const uint8_t *payload, uint8_t len) {
  uint8_t sum = 0;
  for (uint8_t i = 0; i < len; i++) sum += payload[i];
  return sum;
}

// ---------------- DHT producer (binary) ----------------
// Builds the record [0x02][status][temp x10][humi x10][checksum] and queues it.
// On error the payload stays full-length (zeros) so the framing never changes.
void DHTread() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  uint8_t rec[REC_DHT_TOTAL];
  rec[0] = REC_ID_DHT;
  rec[1] = DHT_STATUS_OK;
  rec[2] = rec[3] = rec[4] = rec[5] = 0;   // default payload (error case)

  if (isnan(h) || isnan(t)) {
    rec[1] = DHT_STATUS_READ_FAIL;
  } else if (((h > 0.0f) && (h < 100.0f)) && ((t > -10.0f) && (t < 60.0f))) {
    int16_t  tScaled = (int16_t)lroundf(t * 10.0f);   // 23.5 -> 235
    uint16_t hScaled = (uint16_t)lroundf(h * 10.0f);  // 56.0 -> 560
    rec[2] = (uint8_t)(tScaled & 0xFF);        // little-endian: low byte first
    rec[3] = (uint8_t)((tScaled >> 8) & 0xFF);
    rec[4] = (uint8_t)(hScaled & 0xFF);
    rec[5] = (uint8_t)((hScaled >> 8) & 0xFF);
  } else {
    rec[1] = DHT_STATUS_OUT_RANGE;
  }

  rec[REC_DHT_TOTAL - 1] = payloadChecksum(&rec[1], REC_DHT_LEN);
  ringPush(rec, REC_DHT_TOTAL);
}

// Called every loop(): fire producers that are due and enabled.
void runProducers() {
  if (DHTState && millis() - LastDHT >= DHTInterval) {
    DHTread();
    LastDHT = millis();
  }
}

// ---------------- Turn system ----------------
// Hand the turn back to Ground. In this PoC we transmit the BINARY token
// ([0x00][0x00]) because everything we send is binary now.
void giveTurn() {
  myTurn = false;
  uint8_t tok[REC_EOT_TOTAL] = { REC_ID_EOT, 0 };  // empty payload -> checksum 0
  LoRa.write(tok, REC_EOT_TOTAL);
  LoRa.flush();
  awaitingEoT = true;             // start the recovery timer
  eotSentMs   = millis();
}

// What to do with a complete TEXT line received over the radio.
// Ground -> SAT is still text in this PoC, so this parser is unchanged.
void handleLine(char *line) {
  if (strcmp(line, "0:EoT") == 0) {
    myTurn       = true;          // Ground passed the turn to us
    turnStartMs  = millis();      // safety timeout clock starts now
    awaitingEoT  = false;         // Ground answered - recovery no longer needed
    eotResends   = 0;
    Serial.println(F("Got EoT - my turn"));
  }
  else if (strcmp(line, "2:1") == 0) {
    DHTState = true;
    Serial.println(F("Sensor data ENABLED"));
  } else if (strcmp(line, "2:0") == 0) {
    DHTState = false;
    Serial.println(F("Sensor data DISABLED"));
  } else {
    Serial.println(line);
  }
}

// Collect incoming TEXT bytes into lines (unchanged from the text version)
void pollRadio() {
  while (LoRa.available()) {
    char c = LoRa.read();
    lastRxMs = millis();
    if (c == '\n' || c == '\r') {
      if (rxLen > 0) {
        rxBuf[rxLen] = '\0';
        handleLine(rxBuf);
        rxLen = 0;
      }
    } else if (rxLen < sizeof(rxBuf) - 1) {
      rxBuf[rxLen++] = c;
    }
  }
}

// Our turn: drain the ring, sending one BINARY record per iteration.
bool sendOneRecord() {
  if (ringCount == 0) return false;

  uint8_t rec[REC_DHT_TOTAL];
  uint8_t len = ringPop(rec);
  if (len == 0) return false;

  LoRa.write(rec, len);           // whole record goes out as raw bytes
  LoRa.flush();                   // block only while UART shifts bytes out
  return true;
}

void setup() {
  Serial.begin(115200);
  LoRa.begin(19200);
  delay(100);

  dht.begin();

  Serial.println(F("Waiting for PING..."));
  unsigned long start = millis();
  char ping[12];
  uint8_t pingLen = 0;
  bool handshakeDone = false;

  while (millis() - start < HANDSHAKE_TIMEOUT_MS) {
    while (LoRa.available()) {
      char c = LoRa.read();
      lastRxMs = millis();
      if (c == '\n' || c == '\r') {
        ping[pingLen] = '\0';
      } else if (pingLen < sizeof(ping) - 1) {
        ping[pingLen++] = c;
      }
    }
    if (pingLen > 0 && strcmp(ping, "PING") == 0) {
      Serial.println(F("Got PING, sending PONG"));
      LoRa.print("PONG");
      LoRa.flush();
      handshakeDone = true;
      break;
    }
    delay(5);
  }
  if (handshakeDone) {
    Serial.println(F("Link established. Waiting for first turn..."));
  } else {
    Serial.println(F("Handshake FAILED (no PING)"));
  }
}

void loop() {
  runProducers();                 // ALWAYS queue - turn or no turn

  // Drop a partially-received line if the link has been silent for a while
  if (rxLen > 0 && millis() - lastRxMs > RX_GAP_TIMEOUT_MS) {
    Serial.println(F("RX gap timeout - dropping partial line"));
    rxLen = 0;
  }

  if (myTurn) {
    uint8_t sent = 0;

    // Drain the ring, one record per iteration, checking the safety clock.
    while (sendOneRecord()) {
      sent++;
      if (millis() - turnStartMs >= TURN_SAFETY_MS) {
        Serial.println(F("SAFETY TIMEOUT - handing turn over, records remain"));
        break;
      }
    }
    Serial.print(F("Turn complete: "));
    Serial.print(sent);
    Serial.print(F(" records sent ("));
    Serial.print(ringCount);
    Serial.println(F(" left in ring)"));

    giveTurn();                   // ring empty (or timeout) -> hand over NOW
  } else {
    pollRadio();                  // wait for Ground's text 0:EoT

    // Recovery: if the Ground's EoT never arrived, resend our token so the
    // Ground (stuck waiting for it) takes the turn again.
    if (awaitingEoT && millis() - eotSentMs >= EOT_RETRY_MS) {
      eotResends++;
      Serial.print(F("EoT timeout - resending token (#"));
      Serial.print(eotResends);
      Serial.println(F(")"));
      giveTurn();                 // re-sends the token and restarts the timer
    }
  }
}
