#include <SoftwareSerial.h>

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;  // how long to wait for a PING
const unsigned long TURN_HOLD_MS         = 600;   // how long SAT holds its turn
const unsigned long RX_GAP_TIMEOUT_MS    = 500;   // gap after last byte -> line ended

SoftwareSerial LoRa(10, 11);

// ---------------- Turn system state (mirror of the Ground side) ----------------
bool myTurn = false;              // Ground starts with the turn, so we wait
unsigned long lastRxMs = 0;       // millis() of the last received byte

// ---------------- Heap-free line reader for incoming data ----------------
char    rxBuf[24];
uint8_t rxLen = 0;

// ---------------- Simulated data for the Proof-of-Concept ----------------
uint16_t sensorReadings[] = {1001, 1002, 1003, 1004, 1005,
                             2001, 2002, 2003, 2004, 2005};
const uint8_t NUM_SIM_READINGS = sizeof(sensorReadings) / sizeof(sensorReadings[0]);
uint8_t simIdx = 0;               // which simulated reading to send next

void setup() {
  Serial.begin(115200);           
  LoRa.begin(19200);
  delay(100);

  Serial.println(F("Waiting for PING..."));
  unsigned long start = millis();
  char ping[12];                  // heap-free: fixed buffer instead of String
  uint8_t pingLen = 0;
  bool handshakeDone = false;

  while (millis() - start < HANDSHAKE_TIMEOUT_MS) {
    while (LoRa.available()) {
      char c = LoRa.read();
      lastRxMs = millis();        // any byte means the link is alive
      if (c == '\n' || c == '\r') {
        ping[pingLen] = '\0';     // terminate line so strcmp works
      } else if (pingLen < sizeof(ping) - 1) {
        ping[pingLen++] = c;
      }
      // NOTE: buffer is NOT reset here, so a line split across loop()
      // passes still matches "PING" once its newline arrives.
    }
    if (pingLen > 0 && strcmp(ping, "PING") == 0) {
      Serial.println(F("Got PING, sending PONG"));
      LoRa.print("PONG");
      LoRa.flush();
      handshakeDone = true;
      break;                      // handshake done
    }
    delay(5);
  }

  if (handshakeDone) {
    Serial.println(F("Link established. Waiting for first turn..."));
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
      if (rxLen > 0) {            // complete line received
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

// Our turn: send one simulated reading, hold the channel, pass the turn.
// No ACK: in a strict turn system Ground stays silent while we transmit,
// and our 0:EoT is itself the "turn over" signal - an ACK would be
// redundant protocol (and would force Ground to talk out of turn).
void sendSimulatedTurn() {
  uint16_t value = sensorReadings[simIdx];

  char line[12];
  snprintf(line, sizeof(line), "3:%u", value);   // ID 3 = simulated sensor reading

  Serial.print(F("TX sim reading: "));
  Serial.println(line);

  LoRa.println(line);
  LoRa.flush();
  delay(10);

  simIdx++;
  if (simIdx >= NUM_SIM_READINGS) {
    simIdx = 0;                   // wrap around for endless testing
  }

  // Hold the channel for 600 ms, then hand the turn back to Ground.
  delay(TURN_HOLD_MS);
}

void loop() {
  // Drop a partially-received line if the link has been silent for a while
  if (rxLen > 0 && millis() - lastRxMs > RX_GAP_TIMEOUT_MS) {
    Serial.println(F("RX gap timeout - dropping partial line"));
    rxLen = 0;
  }

  if (myTurn) {
    sendSimulatedTurn();          // sim reading + 600 ms hold
    giveTurn();                   // pass the turn back to Ground
  } else {
    pollRadio();                  // wait for Ground's 0:EoT
  }
}