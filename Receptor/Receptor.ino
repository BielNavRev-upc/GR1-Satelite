#include <SoftwareSerial.h>
// --- Receptor / Ground station con sistema de turnos ---
// Toda la logica de turnos sigue el mismo esquema que Sistema de turnos/GroundStation:
//   * myTurn  = quien tiene la palabra (el enlace es semi-duplex, solo uno puede hablar)
//   * giveTurn() reinicia turnTime Y lastRxMs en cada cesion
//   * "0:EoT" es el token de entrega; se envia SIEMPRE despues de vaciar la cola
//   * los bytes del GUI se leen SIEMPRE (no bloquean) y se acumulan en GCMDBuffer
// Los comandos de la GUI ya no se reenvian al instante: esperan su turno.

// Baud del puerto USB (GUI python / depurador). El codigo viejo usaba 19200; el sistema de turnos usa 115200.
const long BAUD_USB = 115200;

SoftwareSerial LoRa(10,11);                 // RX=10, TX=11  hacia el Emisor

unsigned long turnTime = 0;                 // inicio del turno ACTUAL (se reinicia en cada cesion)
unsigned long lastRxMs = 0;                 // ultima vez que llego una linea completa del satelite
bool myTurn = true;                         // ground arranca con la palabra

const uint8_t maxCMD = 20;                  // comandos de GUI que podemos esperar
uint8_t count = 0;                          // cuantos hay en cola

String GCMD;                                // arma un comando entrante del GUI
String GCMDBuffer[maxCMD];                  // cola FIFO de comandos para el satelite
String SatData;                             // arma una linea entrante del satelite

const unsigned long POLL_MS  = 1500;        // idle: cedemos la palabra cada 3 s
const unsigned long RETRY_MS = 1000;        // silencio total -> recuperamos la palabra

// ---------- prototipos (el IDE los genera solo; aqui van explícitos) ----------
void GUICMDRead();
void GUIQueue(const String &cmd);
void SATUplink();
void SATDownlink();
void SATDataProcessing(const String &line);
bool validarChecksum(const String &payload);
byte calcularChecksum(const String &Frase);
void giveTurn(bool mine, unsigned long now);


void setup() {
  Serial.begin(BAUD_USB);                   // GUI python / depurador
  LoRa.begin(9600);
  turnTime = millis();
  lastRxMs = turnTime;                      // sin esto, el primer RETRY_MS seria inmediato
}

void loop() {
  GUICMDRead();                             // bomba de bytes del GUI en todo momento (nunca bloquea)
  unsigned long now = millis();

  if (myTurn) {
    // Tenemos la palabra: mandamos todo lo esperado y luego entregamos.
    if (count > 0 || now - turnTime >= POLL_MS) {
      SATUplink();                          // no-op si la cola esta vacia (es una pura vuelta de sondeo)
      LoRa.println("0:EoT");                // "ya termine, la palabra es tuya"
      giveTurn(false, now);                 // <-- reinicia turnTime Y lastRxMs
    }
  } else {
    // Escuchando datos del satelite: es la mayor parte del tiempo, asi esta disenado.
    SATDownlink();
    if (millis() - lastRxMs >= RETRY_MS) giveTurn(true, millis());   // silencio: volvemos a sondear
  }
}

// ---------- comandos que vienen del GUI (USB) ----------
void GUICMDRead(){
  while(Serial.available() > 0){
    char c = Serial.read();
    if (c == '\r') continue;                // ignora el CR de un par CRLF
    if (c == '\n'){                         // fin de comando
      GCMD.trim();                          // quita \r y espacios sobrantes
      if (GCMD.length() > 0) GUIQueue(GCMD);
      GCMD = "";
    } else {
      GCMD += c;
    }
  }
}

void GUIQueue(const String &cmd){           // const ref: sin copia ni churn en el heap
  Serial.print("[GUI] comando recibido: ");   // para poder VER que la GUI nos hablo
  Serial.println(cmd);
  String ID = cmd.substring(0,2);
  // Solo se reenvian los IDs que el Emisor sabe interpretar.
  if (ID == "2:" || ID == "3:" || ID == "4:" || ID == "6:" || ID == "7:") {
    if (count >= maxCMD) {                  // si esta llena, avisamos en vez de callar
      Serial.println("[GUI] COLA LLENA: comando descartado");
      return;
    }
    GCMDBuffer[count++] = cmd;              // se envia cuando nos toque hablar
  } else {
    Serial.print("[GUI] ID no reenviado (el Emisor no lo interpreta): ");
    Serial.println(ID);
  }
}

// ---------- subida al satelite ----------
void SATUplink(){
  if (!myTurn) {                            // salvaguardia: nunca deberia llegar aqui sin la palabra
    Serial.println("[BUG] uplink sin turno!");
    return;
  }
  while(count > 0){
    Serial.print("[TX] ");                  // ahora SI se ve cuando sale un comando, y con el turno
    Serial.println(GCMDBuffer[0]);
    LoRa.println(GCMDBuffer[0]);            // una linea por comando, sin decoraciones
    for (uint8_t i = 1; i < count; i++) GCMDBuffer[i - 1] = GCMDBuffer[i];   // corre abajo (FIFO)
    count--;
  }
}

// ---------- bajada del satelite ----------
void SATDownlink(){
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;
    if (c == '\n'){
      SatData.trim();
      if (SatData.length() > 0) SATDataProcessing(SatData);
      SatData = "";
    } else {
      SatData += c;
    }
  }
}

void SATDataProcessing(const String &line){
  lastRxMs = millis();                      // acabamos de oir una linea completa

  String ID = line.substring(0,2);
  String payload = line.substring(2);

  if ((ID == "0:") && (payload == "EoT")) { 
    giveTurn(true, millis());               // recuperamos la palabra
    Serial.println("MyTurn");
    return;
  }

  if (ID == "1:") {                         
    Serial.println("1:");                  
    return;
  }

  // El resto (2: 5: 6: 8:) llega como "datos;checksum" -> se valida antes de mostrarlo
  if (!validarChecksum(payload)) {
    Serial.println("[descartado; checksum]");
    return;
  }
  Serial.print(ID);
  Serial.println(payload);
}

bool validarChecksum(const String &payload){
  int puntoycoma = payload.lastIndexOf(';');
  if (puntoycoma == -1) return false;                      // sin separador no se puede verificar
  String mensajePuro   = payload.substring(0, puntoycoma);
  byte checksumRecibido = payload.substring(puntoycoma + 1).toInt();
  return calcularChecksum(mensajePuro) == checksumRecibido;
}

byte calcularChecksum(const String &Frase){                // misma suma que usa el Emisor
  unsigned int suma = 0;
  for (unsigned int i = 0; i < Frase.length(); i++) {
    suma += (unsigned char)Frase.charAt(i);
  }
  return (byte)(suma % 256);
}

void giveTurn(bool mine, unsigned long now){               // unico punto de cambio de turno
  myTurn   = mine;
  turnTime = now;                                          // arranca el reloj del nuevo turno
  lastRxMs = now;                                          // y el de la vigilancia de silencio
}
