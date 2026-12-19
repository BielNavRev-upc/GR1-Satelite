#include <SoftwareSerial.h>

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;  // how long to wait for a PING
const unsigned long TURN_HOLD_MS         = 600;   // how long SAT holds its turn
const unsigned long RX_GAP_TIMEOUT_MS    = 500;   // gap after last byte -> line ended

// Producer cadences (ms)
const unsigned long PRODUCE_DISTANCE_MS  = 1000;  // 6:Angle:distance
const unsigned long PRODUCE_TEMPS_MS     = 2000;  // 2:TT.T;HH.H
const unsigned long PRODUCE_HEARTBEAT_MS = 3000;  // 1: heartbeat
const unsigned long PRODUCE_COORDS_MS    = 5000;  // 8:X;Y;Z orbit position

SoftwareSerial LoRa(10, 11);

// ---------------- Turn system state (mirror of the Ground side) ----------------
bool myTurn = false;              // Ground starts with the turn, so we wait
unsigned long lastRxMs = 0;       // millis() of the last received byte

// ---------------- Heap-free line reader for incoming data ----------------
char    rxBuf[32];                // 32 covers the 24-char "8:X;Y;Z" + NUL
uint8_t rxLen = 0;

// ---------------- Data ring buffer ----------------
// Every SAT-side "event" is stored here regardless of whose turn it is.
// Text records ("ID:payload") for now; the same layout will later hold
// raw 3-byte binary records for the framing step.
const uint8_t  RING_SIZE = 32;              // power of two -> cheap masking
const uint8_t  REC_LEN   = 25;              // max record text: "8:1234.5;-1234.5;-1234.5" is 24 chars + NUL
char     ringBuf[RING_SIZE][REC_LEN];       // 800 bytes of SRAM
uint8_t  ringHead = 0;                      // next write position
uint8_t  ringTail = 0;                      // next read position
uint8_t  ringCount = 0;                     // records currently stored

// Stores a text record. Returns false if the ring is full (record discarded).
bool ringPush(const char *text) {
  if (ringCount >= RING_SIZE) {
    Serial.println(F("RING FULL - record discarded"));
    return false;
  }
  strncpy(ringBuf[ringHead], text, REC_LEN - 1);
  ringBuf[ringHead][REC_LEN - 1] = '\0';
  ringHead = (ringHead + 1) & (RING_SIZE - 1);   // wrap via bitmask
  ringCount++;
  return true;
}

// Copies the oldest record into buf. Returns false if empty.
bool ringPop(char *buf) {
  if (ringCount == 0) return false;
  strncpy(buf, ringBuf[ringTail], REC_LEN);
  ringTail = (ringTail + 1) & (RING_SIZE - 1);   // wrap via bitmask
  ringCount--;
  return true;
}

// ---------------- Simulated data sources ----------------
unsigned long nextDistanceMs  = 0;
unsigned long nextTempsMs     = 0;
unsigned long nextHeartbeatMs = 0;
unsigned long nextCoordsMs    = 0;

// Simulated state that drifts each time a producer fires
float simLat = 51.5f, simLon = -0.1f, simAlt = 408.0f;   // for 8:X;Y;Z
float simAngle = 0.0f;                                    // for 6:Angle:distance
float simTemp  = 21.0f, simHum = 45.0f;                   // for 2:TT.T;HH.H
uint8_t hbBeat = 0;                                       // for 1: beat counter

// --- Producer 1: distance/angle sweep, every 1 s ---
void produceDistance() {
  simAngle += 7.3f;
  if (simAngle > 180.0f) simAngle -= 180.0f;              // stay within 0..180
  uint16_t dist = (uint16_t)(100 + (millis() / 100UL) % 400);  // 100..500

  char line[REC_LEN];
  snprintf(line, sizeof(line), "6:%u:%u", (unsigned)simAngle, (unsigned)dist);
  ringPush(line);
}

// --- Producer 2: temperature & humidity, every 2 s ---
void produceTemps() {
  simTemp += 0.4f;  if (simTemp > 30.0f) simTemp = 15.0f; // oscillate 15..30 C
  simHum  += 0.7f;  if (simHum  > 60.0f) simHum  = 40.0f; // oscillate 40..60 %

  char line[REC_LEN];
  snprintf(line, sizeof(line), "2:%u.%u;%u.%u",
           (unsigned)simTemp, (unsigned)((simTemp - (int)simTemp) * 10),
           (unsigned)simHum,  (unsigned)((simHum  - (int)simHum ) * 10));
  ringPush(line);
}

// --- Producer 3: heartbeat, every 3 s ---
void produceHeartbeat() {
  hbBeat++;
  char line[REC_LEN];
  snprintf(line, sizeof(line), "1:%u", hbBeat);
  ringPush(line);
}

// --- Producer 4: orbit coordinates, every 5 s ---
void produceCoords() {
  // slow simulated orbit: everything stays within +/-1234.5 so the
  // "longest message" format 8:X;Y;Z is exercised
  simLat += 0.9f;  if (simLat >  1234.5f) simLat = -1234.5f;
  simLon += 1.3f;  if (simLon >  1234.5f) simLon = -1234.5f;
  simAlt += 0.5f;  if (simAlt >  1234.5f) simAlt = -1234.5f;

  char line[REC_LEN];
  snprintf(line, sizeof(line), "8:%u.%u;%u.%u;%u.%u",
           (unsigned)simLat, (unsigned)((simLat - (int)simLat) * 10),
           (unsigned)simLon, (unsigned)((simLon - (int)simLon) * 10),
           (unsigned)simAlt, (unsigned)((simAlt - (int)simAlt) * 10));
  ringPush(line);
}

// Called every loop(): fire whichever producers are due. This runs whether
// it is SAT's turn or not - data is always queued, never sent directly.
void runProducers() {
  unsigned long now = millis();

  if ((long)(now - nextDistanceMs)  >= 0) { nextDistanceMs  += PRODUCE_DISTANCE_MS;  produceDistance();  }
  if ((long)(now - nextTempsMs)     >= 0) { nextTempsMs     += PRODUCE_TEMPS_MS;     produceTemps();     }
  if ((long)(now - nextHeartbeatMs) >= 0) { nextHeartbeatMs += PRODUCE_HEARTBEAT_MS; produceHeartbeat(); }
  if ((long)(now - nextCoordsMs)    >= 0) { nextCoordsMs    += PRODUCE_COORDS_MS;    produceCoords();    }
}

void setup() {
  Serial.begin(115200);
  LoRa.begin(19200);
  delay(100);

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
    Serial.println(F("Link established. Producers running, waiting for first turn..."));
    unsigned long t = millis();
    nextDistanceMs  = t + PRODUCE_DISTANCE_MS;
    nextTempsMs     = t + PRODUCE_TEMPS_MS;
    nextHeartbeatMs = t + PRODUCE_HEARTBEAT_MS;
    nextCoordsMs    = t + PRODUCE_COORDS_MS;
  } else {
    Serial.println(F("Handshake FAILED (no PING)"));
  }
}

// Hand the turn back to Ground
void giveTurn() {
  myTurn = false;
  LoRa.println("0:EoT");
  LoRa.flush();
  Serial.println(F("DEBUG: TX EoT"));
}

// What to do with a complete line received over the radio
void handleLine(char *line) {
  if (strcmp(line, "0:EoT") == 0) {
    myTurn = true;                // Ground passed the turn to us
    Serial.println(F("Got EoT - my turn"));
  } else {
    Serial.println(line);         // echo anything else for debugging
  }
}

// Collect incoming bytes into lines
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
    // lines longer than rxBuf are dropped
  }
}

// Our turn: drain the whole ring buffer to Ground, then hand the turn over.
// Producers keep queuing during the drain and during Ground's turn - that's
// the whole point: turns only RELEASE data, they never gate production.
void sendTurnData() {
  char rec[REC_LEN];
  uint8_t sent = 0;

  while (ringPop(rec)) {
    LoRa.println(rec);
    LoRa.flush();                 // wait until bytes are shifted out
    delay(10);                    // let the LoRa module finish the packet

    Serial.print(F("TX["));
    Serial.print(sent);
    Serial.print(F("] "));
    Serial.println(rec);
    sent++;
  }

  Serial.print(F("Turn complete: "));
  Serial.print(sent);
  Serial.println(F(" records sent"));

  // Hold the channel so Ground sees a stable turn length, then pass it.
  delay(TURN_HOLD_MS);
}

void loop() {
  runProducers();                 // ALWAYS queue - turn or no turn

  // Drop a partially-received line if the link has been silent for a while
  if (rxLen > 0 && millis() - lastRxMs > RX_GAP_TIMEOUT_MS) {
    Serial.println(F("RX gap timeout - dropping partial line"));
    rxLen = 0;
  }

  if (myTurn) {
    sendTurnData();               // drain ring -> hold -> (then) give turn
    giveTurn();                   // pass the turn back to Ground
  } else {
    pollRadio();                  // wait for Ground's 0:EoT
  }
}