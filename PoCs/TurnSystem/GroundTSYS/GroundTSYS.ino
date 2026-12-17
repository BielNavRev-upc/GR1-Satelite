#include <SoftwareSerial.h>

SoftwareSerial lora(10, 11);    // RX, TX 

// ---- Timing ----
const unsigned long GROUND_TURN_MS       = 500;
const unsigned long LISTEN_TIMEOUT_MS    = 2000;
const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;
const int           HANDSHAKE_RETRIES    = 3;

// ---- Command ring buffer ----
const int COMMAND_BUFFER_SIZE = 16;
const int COMMAND_MAX_LEN     = 16;

char commandBuffer[COMMAND_BUFFER_SIZE][COMMAND_MAX_LEN];
int bufferHead  = 0;
int bufferTail  = 0;
int bufferCount = 0;

unsigned long turnStart;
unsigned long waitStart;

void setup() {
  Serial.begin(115200);         
  lora.begin(19200);

  Serial.println("Ground: establishing comm link");
  if (!handshake()) {
    Serial.println("Ground: handshake FAILED - check link");
    while (true) {              // halt safely
      delay(1000);
    }
  }
  Serial.println("Ground: link established");
  delay(1000);                  // "Wait 1s"
}

void loop() {
  readGuiCommands();            
  runTurnCycle();
}

// HANDSHAKE

bool handshake() {
  for (int attempt = 1; attempt <= HANDSHAKE_RETRIES; attempt++) {
    unsigned long start = millis();

    uplink("PING");
    Serial.println("Ground: PING sent");

    while (millis() - start < HANDSHAKE_TIMEOUT_MS) {
      String packet = readPacket();
      if (packet == "PONG") {
        Serial.println("Ground: PONG received");
        return true;
      }
    }
    Serial.println("WARN: handshake timeout");
  }
  return false;
}

// TURN CYCLE

void runTurnCycle() {
  // Reset turn counter
  turnStart = millis();

  while (millis() - turnStart < GROUND_TURN_MS && bufferCount > 0) {
    uplink(commandBuffer[bufferTail]);
    bufferTail = (bufferTail + 1) % COMMAND_BUFFER_SIZE;
    bufferCount--;
  }

  // Give turn to SAT
  uplink("TURN");
  listenMode();
}

// ================= LISTEN MODE =================

void listenMode() {
  waitStart = millis();          // reset timer 

  while (true) {
    // satellite data: "ID:data;data;...;checksum"
    String packet = readPacket();

    if (packet.length()) {
      if (!verifyChecksum(packet)) {
        Serial.println("ERR: failed checksum");
        continue;                // discard, keep listening
      }

      // "Has received EoT signal?"
      if (packet == "EOT") {
        return;                  // SAT's turn is done
      }

      Serial.println(packet);
    }

    // "Have 2000ms passed?"
    if (millis() - waitStart >= LISTEN_TIMEOUT_MS) {
      Serial.println("TIMEOUT: turn wait");
      return;                    // back to give turn -> re-sync
    }
  }
}

// ================= GUI COMMAND BUFFER =================

void readGuiCommands() {
  static char partial[COMMAND_MAX_LEN];
  static int partialLen = 0;

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      partial[partialLen] = '\0';
      if (partialLen > 0 && bufferCount < COMMAND_BUFFER_SIZE) {
        strcpy(commandBuffer[bufferHead], partial);
        bufferHead = (bufferHead + 1) % COMMAND_BUFFER_SIZE;
        bufferCount++;
      }
      partialLen = 0;
    } else if (partialLen < COMMAND_MAX_LEN - 1) {
      partial[partialLen++] = c;
    }
  }
}

// ================= HELPERS =================

// Read one complete packet from LoRa (newline-delimited)
String readPacket() {
  String packet = "";
  while (lora.available()) {
    char c = lora.read();
    if (c == '\n') break;
    packet += c;
  }
  // Partial data stays in the stream for the next call
  return packet;
}

// Calculate checksum: sum of all bytes, wrapped to 0-255
byte calcularChecksum(String frase) {
  unsigned int suma = 0;
  for (unsigned int i = 0; i < frase.length(); i++) {
    suma += (unsigned char)frase.charAt(i);
  }
  return (byte)(suma % 256);
}

// Verify "payload:checksum" — payload may contain any characters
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