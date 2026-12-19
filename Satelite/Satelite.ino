#include <SoftwareSerial.h>
#include <DHT.h>

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;  // how long to wait for a PING
const unsigned long TURN_SAFETY_MS = 800;
const unsigned long RX_GAP_TIMEOUT_MS    = 500;   // gap after last byte -> line ended
const unsigned long EOT_RETRY_MS = 5000;  

// DHT11 on pin 2
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// HCSR04 Pin6,5
#define TrigPin 6
#define EchoPin 5

bool RadarState = false;
unsigned long RadarInterval = 1750;   // radar producer cadence
unsigned long LastRAD = 0;
int Angulo = 0;                             // 0..180 sweep position
int Direccion = 1;                          // +1 = up, -1 = down

// Master switch for sensor data (toggled by Ground commands 2:1 / 2:0)
bool DHTState = false;
unsigned long DHTInterval = 2000;
unsigned long LastDHT = 0;

// ---------------- Temperature average (sliding window of 10 samples) ----------------
float   ultimos10Temp[10];        // circular buffer with the last 10 temperatures
uint8_t indiceTemp = 0;           // next write position
uint8_t totalTemperaturas = 0;    // samples collected so far (saturates at 10)
float   limiteTempMedia = 0;      // average alarm threshold (set via ID 3)
uint8_t contadorMediasAltas = 0;  // consecutive averages above the threshold
bool    alarmaMediaActiva = false;

// Master switch for average processing (toggled by Ground commands 4:1 / 4:0)
bool MediaState = false;

SoftwareSerial LoRa(10, 11);

// ---------------- Turn system state (mirror of the Ground side) ----------------
bool myTurn = false;              // Ground starts with the turn, so we wait
unsigned long lastRxMs = 0;       // millis() of the last received byte
unsigned long turnStartMs = 0;
// EoT-token recovery: armed when we transmit our 0:EoT. If the Ground's EoT
// does not show up within EOT_RETRY_MS, we resend our own token to restart
// the turn system (the Ground would otherwise wait forever for it).
bool        awaitingEoT = false;  // true while our EoT is in flight
unsigned long eotSentMs = 0;      // millis() of our last EoT transmission
uint8_t     eotResends  = 0;      // resends issued for the current token

// ---------------- Heap-free line reader for incoming data ----------------
char    rxBuf[48];                // 48 covers orbit + DHT records + NUL
uint8_t rxLen = 0;

// ---------------- Data ring buffer ----------------
// Text records ("ID:payload;checksum") for now; same layout will later hold
// raw binary records for the framing step.
const uint8_t  RING_SIZE = 16;              // power of two -> cheap masking (user reduced from 32 for SRAM)
const uint8_t  REC_LEN   = 48;              // max record text + NUL (orbit records ~33 chars)
char     ringBuf[RING_SIZE][REC_LEN];       // 1280 bytes of SRAM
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


// Forward declaration (defined below)
uint8_t calculateChecksum(const char *s);

// ---------------- Orbit propagation ----------------
#define DEG2GRAD (PI / 180.0)
const float MU = 398600.4418;     // Earth gravitational parameter (km^3/s^2)
const float A  = 6790.0;          // semi-major axis (km)
const float ECC = 0.0;            // eccentricity
const float INC = 97.0 * DEG2GRAD;   // inclination
const float RA  = 30.0 * DEG2GRAD;   // RAAN
const float ARG = 10.0 * DEG2GRAD;   // argument of perigee
const float N = sqrt(MU / (A * A * A));  // mean motion (rad/s)
const float Escala_T = 30.0;      // time scaling factor
const unsigned long OrbitInterval = 5000;   // orbit producer cadence

unsigned long epochMs = 0;        // mission epoch (set at handshake)
unsigned long LastOrbit = 0;      // next orbit production time

// Master switch for orbit data (toggled by Ground commands 8:1 / 8:0)
bool OrbitState = false;

// Keep angle in [-pi, pi]
float limpiarAngulo(float a) {
  a = fmod(a, 2.0 * PI);
  if (a > PI) a -= 2.0 * PI;
  if (a < -PI) a += 2.0 * PI;
  return a;
}

// Solve Kepler's equation via Newton-Raphson
float eqKeplerSolv(float M, float e) {
  M = limpiarAngulo(M);
  float E = M + e * sin(M);
  for (int k = 0; k < 8; k++) {
    E -= (E - e * sin(E) - M) / (1.0 - e * cos(E));
  }
  return E;
}

// Propagate orbit to time t (seconds since epoch, scaled)
void calcOrbit(float t, float &x, float &y, float &z, float &r) {
  float M = limpiarAngulo(N * t);
  float E = eqKeplerSolv(M, ECC);
  float nu = atan2(sqrt(1.0 - ECC * ECC) * sin(E), cos(E) - ECC);  // true anomaly
  r = A * (1.0 - ECC * cos(E));

  float xo = r * cos(nu), yo = r * sin(nu);
  float x1 = xo * cos(ARG) - yo * sin(ARG);
  float y1 = xo * sin(ARG) + yo * cos(ARG);
  float y2 = y1 * cos(INC);
  float z2 = y1 * sin(INC);
  x = x1 * cos(RA) - y2 * sin(RA);
  y = x1 * sin(RA) + y2 * cos(RA);
  z = z2;
}

// Orbit producer: every 5 s when enabled
void OrbitSim() {
  float t = (millis() - epochMs) / 1000.0 * Escala_T;
  float x, y, z, r;
  calcOrbit(t, x, y, z, r);

  // Format "8:x;y;z" with 2 decimal places
  char xBuf[12], yBuf[12], zBuf[12];
  dtostrf(x, 0, 2, xBuf);
  dtostrf(y, 0, 2, yBuf);
  dtostrf(z, 0, 2, zBuf);

  char line[REC_LEN];
  snprintf(line, sizeof(line), "8:%s;%s;%s", xBuf, yBuf, zBuf);

  uint8_t cs = calculateChecksum(line);
  size_t len = strlen(line);
  snprintf(line + len, sizeof(line) - len, ";%u", cs);

  ringPush(line);
}

// ---------------- Checksum ----------------
// Same algorithm as the old calcularChecksum: sum of all chars, mod 256
uint8_t calculateChecksum(const char *s) {
  uint8_t sum = 0;
  for (uint8_t i = 0; s[i] != '\0'; i++) {
    sum += (uint8_t)s[i];
  }
  return sum;
}

// ---------------- Real sensor producer ----------------
unsigned long nextDhtMs = 0;

void DHTread() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  char line[REC_LEN];

  if (!isnan(h) && !isnan(t)) {
    if (((h > 0.0f) && (h < 100.0f)) && ((t > -10.0f) && (t < 60.0f))) {
      // Build "2:temp;humi" using a scratch buffer first (dtostrf into the
      // destination buffer while formatting would be undefined behavior).
      char tBuf[8], hBuf[8];
      dtostrf(t, 0, 1, tBuf);
      dtostrf(h, 0, 1, hBuf);
      snprintf(line, sizeof(line), "2:%s;%s", tBuf, hBuf);

      uint8_t cs = calculateChecksum(line);
      // Append ";checksum"
      size_t len = strlen(line);
      snprintf(line + len, sizeof(line) - len, ";%u", cs);
      ringPush(line);
      if (MediaState) ProcesarMediaSatelite(t);
    } else {
      ringPush("2:E");   // out of range
    }
  } else {
    ringPush("2:E");     // read failed
  }
}

void ProcesarMediaSatelite(float t) {
  ultimos10Temp[indiceTemp] = t;
  indiceTemp = (indiceTemp + 1) % 10;
  if (totalTemperaturas < 10) {
    totalTemperaturas++;
  }

  if (totalTemperaturas == 10) {
    float suma = 0;
    for (uint8_t i = 0; i < 10; i++) {
      suma += ultimos10Temp[i];
    }
    float mediaActual = suma / 10.0;

    // Build "5:avg;checksum" with the same heap-free record style as the
    // DHT/orbit records (the original String version would fragment SRAM).
    char  mediaBuf[12];
    dtostrf(mediaActual, 0, 2, mediaBuf);
    char line[REC_LEN];
    snprintf(line, sizeof(line), "5:%s", mediaBuf);

    uint8_t cs = calculateChecksum(line);
    size_t len = strlen(line);
    snprintf(line + len, sizeof(line) - len, ";%u", cs);

    ringPush(line);

    if (mediaActual > limiteTempMedia) {
      contadorMediasAltas++;
      if (contadorMediasAltas >= 3) {
        alarmaMediaActiva = true;
      }
    } else {
      contadorMediasAltas = 0;
      alarmaMediaActiva = false;
    }
  }
}

// ---------------- Ultrasonic radar producer ----------------
// Single ping + distance. Returns false if no echo within the timeout.
bool EnviarRAD(int angulo) {
  digitalWrite(TrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(TrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(TrigPin, LOW);

  long echo = pulseIn(EchoPin, HIGH, 30000UL);   // 30 ms timeout (~5 m).
                                                 // Default is 1 s, which froze the loop
  if (echo == 0) return false;                   // no echo -> out of range / no object

  float dist = echo * 0.034 / 2.0;

  char line[REC_LEN];
  char dBuf[10];
  dtostrf(dist, 0, 1, dBuf);                            // scratch buffer first
  snprintf(line, sizeof(line), "6:%d;%s", angulo, dBuf);

  uint8_t cs = calculateChecksum(line);
  size_t len = strlen(line);
  snprintf(line + len, sizeof(line) - len, ";%u", cs);

  ringPush(line);
  return true;
}

// Radar producer: sweep 0..180 and ping once per cadence
void Radar() {
  Angulo += Direccion;

  if (Angulo >= 180) {
    Angulo = 180;
    Direccion = -1;
  } else if (Angulo <= 0) {
    Angulo = 0;
    Direccion = 1;
  }

  EnviarRAD(Angulo);
}

// Called every loop(): fire producers that are due and enabled.
void runProducers() {
  if (DHTState && millis()-LastDHT >= DHTInterval) {
    DHTread();
    LastDHT = millis();
  }
  if (OrbitState && millis()-LastOrbit >= OrbitInterval) {
    OrbitSim();
    LastOrbit = millis();
  }
  if (RadarState && millis()-LastRAD >= RadarInterval) {
    Radar();
    LastRAD = millis();
  }
}

// Hand the turn back to Ground
void giveTurn() {
  myTurn = false;
  LoRa.println("0:EoT");
  LoRa.flush();
  awaitingEoT = true;             // start the recovery timer
  eotSentMs   = millis();
  Serial.println(F("DEBUG: TX EoT"));
}

// What to do with a complete line received over the radio
// (Ground -> SAT commands will arrive here once Ground sends them)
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
  } else if (strcmp(line, "8:1") == 0) {
    OrbitState = true;
    Serial.println(F("Orbit data ENABLED"));
  } else if (strcmp(line, "8:0") == 0) {
    OrbitState = false;
    Serial.println(F("Orbit data DISABLED"));
  } else if (strcmp(line, "6:1") == 0) {
    RadarState = true;
    Serial.println(F("Radar data ENABLED"));
  } else if (strcmp(line, "6:0") == 0) {
    RadarState = false;
    Serial.println(F("Radar data DISABLED"));
  } else if (strcmp(line, "4:1") == 0) {
    MediaState = true;
    Serial.println(F("Temp average ENABLED"));
  } else if (strcmp(line, "4:0") == 0) {
    MediaState = false;
    Serial.println(F("Temp average DISABLED"));
  } else if (strncmp(line, "3:", 2) == 0) {
    // Temperature-average alarm threshold (float payload, e.g. "3:30.5")
    limiteTempMedia = atof(line + 2);
    contadorMediasAltas = 0;        // fresh counter for the new threshold
    Serial.print(F("Temp average limit set to "));
    Serial.println(limiteTempMedia);
  } else if (strncmp(line, "7:", 2) == 0) {
    // DHT cadence in ms, clamped to 2000..10000 ms
    long ms = atol(line + 2);
    if (ms < 2000L) ms = 2000L;
    if (ms > 10000L) ms = 10000L;
    DHTInterval = (unsigned long)ms;
    Serial.print(F("DHT cadence set to "));
    Serial.print(ms);
    Serial.println(F(" ms"));
  } else if (strncmp(line, "9:", 2) == 0) {
    // Radar cadence in ms, clamped to 1750..5000 ms
    long ms = atol(line + 2);
    if (ms < 1750L) ms = 1750L;
    if (ms > 5000L) ms = 5000L;
    RadarInterval = (unsigned long)ms;
    Serial.print(F("Radar cadence set to "));
    Serial.print(ms);
    Serial.println(F(" ms"));
  } else {
    Serial.println(line);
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
  }
}

// Our turn: drain the whole ring buffer to Ground, then hand the turn over.
void sendTurnData() {
  char rec[REC_LEN];
  uint8_t sent = 0;

  while (ringPop(rec)) {
    LoRa.println(rec);
    LoRa.flush();
    delay(10);

    Serial.print(F("TX["));
    Serial.print(sent);
    Serial.print(F("] "));
    Serial.println(rec);
    sent++;
  }

  Serial.print(F("Turn complete: "));
  Serial.print(sent);
  Serial.println(F(" records sent"));
}

bool sendOneRecord() {
  if (ringCount == 0) return false;

  char rec[REC_LEN];
  ringPop(rec);

  LoRa.println(rec);
  LoRa.flush();                   // block only while UART shifts bytes out

  Serial.print(F("TX "));
  Serial.println(rec);
  return true;
}

void setup() {
  Serial.begin(115200);
  LoRa.begin(19200);
  delay(100);

  dht.begin();

  pinMode(TrigPin, OUTPUT);
  pinMode(EchoPin, INPUT);
  digitalWrite(TrigPin, LOW);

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
    epochMs   = millis();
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
    // Producers keep queuing between iterations - nothing is gated.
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
    pollRadio(); 

    if (awaitingEoT && millis() - eotSentMs >= EOT_RETRY_MS) {
      eotResends++;
      Serial.print(F("EoT timeout - resending token (#"));
      Serial.print(eotResends);
      Serial.println(F(")"));
      giveTurn();                 // re-sends 0:EoT and restarts the timer
    }                 // wait for Ground's 0:EoT
  }
}