// ---- Proof of concept: buffer commands in LISTEN turns, blast them all in one short SPEAK burst ----

const uint8_t  MAX_CMDS   = 20;          // how many commands can be waiting
const unsigned long LISTEN_MS = 3000;    // length of a listening turn (most of the time)

String queue[MAX_CMDS];                  // buffered commands, oldest at index 0
uint8_t count = 0;                       // how many are waiting
String line;                             // command being assembled from serial bytes

unsigned long turnStart = 0;             // millis() when the current turn began
bool speaking = false;                   // false = LISTEN, true = SPEAK burst

void setup() {
  Serial.begin(115200);
  turnStart = millis();
}

void loop() {
  // ---------- read: non-blocking, runs in both phases ----------
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n') {                     // end of a command
      line.trim();                       // drops the \r and any spaces
      if (line.length() > 0 && count < MAX_CMDS) queue[count++] = line;
      line = "";
    } else {
      line += c;
    }
  }

  unsigned long now = millis();

  if (!speaking) {
    // LISTEN turn finished -> open the speaking burst
    if (now - turnStart >= LISTEN_MS) {
      speaking  = true;
      Serial.println("Begin Speak");
      turnStart = now;                   // remember when the burst began (for diagnostics)
    }
    return;                              // nothing else to do while listening
  }

  // ---------- SPEAK: fire the entire queue in a single burst ----------
  while (count > 0) {                    // one iteration drains everything queued
    Serial.println(queue[0]);            // <-- replace with real TX later
    for (uint8_t i = 1; i < count; i++) queue[i - 1] = queue[i];   // shift down (FIFO)
    count--;
  }

  speaking  = false;
  Serial.println("Begin Listen");                     // burst done -> back to listening
  turnStart = millis();                  // restart the listen clock
}