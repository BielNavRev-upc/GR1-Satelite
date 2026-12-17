#include <SoftwareSerial.h>

SoftwareSerial lora(10, 11);    // RX, TX — LoRa at 19200

// ---- Timing ----
const unsigned long SAT_TURN_MS        = 800;
const unsigned long WAIT_TIMEOUT_MS    = 2000;

// ---- Sensor data ring buffer ----
// Format matches Ground: "ID:data;data;...;checksum"
const int SENSOR_BUFFER_SIZE = 16;
const int SENSOR_MAX_LEN     = 48;   // generous for "ID:d;d;d;chk"

char sensorBuffer[SENSOR_BUFFER_SIZE][SENSOR_MAX_LEN];
int bufferHead  = 0;   // next write slot
int bufferTail  = 0;   // next read slot
int bufferCount = 0;

unsigned long turnStart;
unsigned long waitStart;

void setup() {
  Serial.begin(115200);
  lora.begin(19200);

  // Handshake: respond to Ground's PING with PONG
  Serial.println("SAT: waiting for PING");
  while (true) {
    String packet = readPacket();
    if (packet == "PING") {
      uplink("PONG");
      Serial.println("SAT: PONG sent");
      break;
    }
  }
  delay(1000);
}

void loop() {
  readSensors();             // continuously fill buffer (placeholder)
  runTurnCycle();
}

// ================= TURN CYCLE =================

void runTurnCycle() {
  // Process ground commands (loop until EoT or timeout)
  processGroundCommands();

  // Reset counter
  turnStart = millis();

  // Send data loop: until buffer empty or 800ms
  while (millis() - turnStart < SAT_TURN_MS && bufferCount > 0) {
    String packet = formatSensorPacket(bufferTail);
    uplink(packet);
    bufferTail = (bufferTail + 1) % SENSOR_BUFFER_SIZE;
    bufferCount--;
  }

  // "Is sensor data buffer empty?" Yes → give turn to ground
  uplink("EOT");
  listenMode();
}

// ================= WAIT FOR EoT =================

void processGroundCommands() {
  waitStart = millis();          // reset wait timer ONCE, here

  while (true) {
    String packet = readPacket();

    if (packet.length()) {
      // Commands may carry checksums — verify before acting
      if (verifyChecksum(packet)) {
        if (packet == "EOT") {
          return;                  // Ground's turn is done
        }
        executeCommand(packet);    // opaque: forward to GUI / handle
      } else {
        Serial.println("ERR: failed checksum");
        // discard, keep waiting
      }
    }

    // "Have 2000ms passed?"
    if (millis() - waitStart >= WAIT_TIMEOUT_MS) {
      Serial.println("TIMEOUT: waiting for EoT");
      return;                      // lost EoT — reclaim turn anyway
    }
  }
}

// ================= LISTEN MODE (after sending) =================

void listenMode() {
  waitStart = millis();

  while (true) {
    String packet = readPacket();

    if (packet.length()) {
      if (verifyChecksum(packet)) {
        executeCommand(packet);
      } else {
        Serial.println("ERR: failed checksum");
      }
    }

    // Bounded wait so a lost command can't lock SAT here
    if (millis() - waitStart >= WAIT_TIMEOUT_MS) {
      Serial.println("TIMEOUT: post-turn listen");
      return;
    }
  }
}

// ================= SENSOR BUFFER =================

// Placeholder: replace with your actual sensor reads.
// Queues readings as "ID:data;data" (checksum added at send time).
void readSensors() {
  static unsigned long lastRead = 0;
  if (millis() - lastRead < 50) return;   // read sensors every 50ms
  lastRead = millis();

  queueSensor("1", "42");                 // example reading
}

void queueSensor(const char* id, const char* data) {
  if (bufferCount >= SENSOR_BUFFER_SIZE) {
    // Buffer full: drop oldest (ring overwrite)
    bufferTail = (bufferTail + 1) % SENSOR_BUFFER_SIZE;
    bufferCount--;
  }
  snprintf(sensorBuffer[bufferHead], SENSOR_MAX_LEN, "%s;%s", id, data);
  bufferHead = (bufferHead + 1) % SENSOR_BUFFER_SIZE;
  bufferCount++;
}

// Build "ID:data;data;...;checksum" — checksum over everything
// before the last ';' (matches Ground's verifyChecksum)
String formatSensorPacket(int slot) {
  String payload = String(sensorBuffer[slot]);
  return payload + ";" + calcularChecksum(payload);
}

// ================= COMMAND HANDLING =================

void executeCommand(String packet) {
  // Strip checksum field before forwarding
  int chkIndx = packet.lastIndexOf(';');
  String cmd = (chkIndx > 0) ? packet.substring(0, chkIndx) : packet;
  Serial.println(cmd);   // relay to GUI / act on it
}

// ================= HELPERS (same as Ground) =================

String readPacket() {
  String packet = "";
  while (lora.available()) {
    char c = lora.read();
    if (c == '\n') break;
    packet += c;
  }
  return packet;
}

byte calcularChecksum(String frase) {
  unsigned int suma = 0;
  for (unsigned int i = 0; i < frase.length(); i++) {
    suma += (unsigned char)frase.charAt(i);
  }
  return (byte)(suma % 256);
}

bool verifyChecksum(String packet) {
  int chkIndx = packet.lastIndexOf(';');
  if (chkIndx < 0) return true;              // plain packets (TURN, EOT) pass

  String payload  = packet.substring(0, chkIndx);
  byte  received = packet.substring(chkIndx + 1).toInt();
  return received == calcularChecksum(payload);
}

void uplink(String payload) {
  lora.println(payload);
}