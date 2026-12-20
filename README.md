# Proyecto de CC: Satelite Grupo 1 2026/2027
Biel Navarro, Laia Almira, Nicolás Sobrino

Sistema de satelite capaz de leer datos de sensores de temperatura, humedad y ultrasonidos (radar) y enviarlos a una estacion de tierra para representarlos en una GUI con python y con la misma GUI enviar comandos de vuelta al arduino satelite.
## Version 1
Creación e inicio del proyecto.
En esta fase del proyecto conectamos dos placas de Arduino por cable en los puertos TX y RX para que el Arduino que cumple la función de satélite sea capaz de enviar datos a otro Arduino el cual funcionará como una estación de tierra y podrá, a través de una interfaz gráfica sencilla, mostrar los datos recibidos de temperatura y humedad. 
<img width="400" height="400" alt="Imagen" src="v1.png" /> 

[![Video de la versión 1](https://img.youtube.com/vi/4q85jlGGamI/hqdefault.jpg)](https://youtu.be/4q85jlGGamI)

### 1.1 El Arduino satélite
El satélite tiene conectado un sensor de temperatura y humedad, el cual hará su función en periodos de tiempo determinados desde el código de Arduino y tiene una función incorporada para comprobar la correcta lectura de datos, la cual enviará un mensaje de error de lectura en caso de que ocurra. Además, el satélite enviará o dejará de enviar los datos a partir del momento en que la estación de tierra envíe un mensaje determinado. También se dispone de un led para confirmar el funcionamiento del satélite. 

Por lo tanto, en la versión 1 nuestro satélite es capaz de:

-1º Leer datos de temperatura y humedad y enviarlos al receptor a 9600 baudens.

-2º Comprobar que dichas lecturas son correctas y reaccionar en su debido caso.

-3º Enviar o dejar de enviar los datos según el receptor, desde la interfaz gráfica, se lo ordene.

-4º Mostrarnos que funciona con un led a modo de heartbeat.


El código del satélite durante las versión 1 es el siguiente:
<details>
   
```
// Variables globales
const int led1=12;
bool enviar = false;
const long interval1=1000;
bool stateLed1=LOW;

#include <SoftwareSerial.h>
#include <DHT.h>
// Definición de pines y tipo para el sensor DHT11
#define DHTPIN 2
#define DHTTYPE DHT11
// Instancia del sensor DHT (en el pin 2)
DHT dht(DHTPIN, DHTTYPE);
SoftwareSerial mySerial(10, 11); //// Configuración de puerto serie; RX, TX 
void setup() {
// Configura el pin del LED como salida digital
   pinMode(led1, OUTPUT);
   //nextMillis1 = millis() + interval1;
   // Inicializa el puerto serie por software
   mySerial.begin(9600);
   mySerial.println("Empezamos");
   // Inicializa el puerto serie por hardware
   Serial.begin(9600);
   // Inicialización del sensor
   dht.begin();
}
void loop() {
   
        // Ya toca cambiar, alterna el estado del led
        if (stateLed1 == LOW)
             stateLed1 = HIGH;
        else
             stateLed1 = LOW;
        // Aplica el cambio de estado
        digitalWrite(led1, stateLed1);
        // Siguiente instante en el que habrá que cambiar
        //nextMillis1 = millis() + interval1;
   // Lee si hay algún mensaje de la interfaz
   char mensaje = mySerial.read();
   // Activa el envío de datos si recibe 'i' (Inicio)
   if(mensaje == 'i'){
      enviar = true;
   } else if (mensaje == 'p'){ // Desactiva el envío de datos si recibe 'p' (Parar)
      enviar = false;
   }
   if(enviar){
      float h = dht.readHumidity(); //Lee humedad
      float t = dht.readTemperature(); //Lee temperatura
      if (isnan(h) || isnan(t)) // Comprueba si ha ocurrido algún error al leer
         Serial.println("Error al leer el sensor DHT11");
      else { // Envía los datos
         mySerial.print(t);
         mySerial.print(":");
         mySerial.println(h);
      }
   }
   delay(1000);
}
```
</details>

### 1.2 El Arduino receptor
El receptor recibirá los datos de temperatura y los enviará a una interfaz gráfica para que el usuario pueda analizar los resultados en una gráfica temperatura&humedad-tiempo. A su vez, desde la interfaz gráfica el usuario puede detener o iniciar la lectura de datos a través de un botón de inicio y parada, señal que la interfaz enviará al receptor, y a su vez el receptor al satélite, deteniendo el funcionamiento del sensor hasta que se vuelva a accionar el botón.

Por lo tanto, en la versión 1 nuestro receptor es capaz de:

-1º Recibir datos de temperatura y humedad y enviarlos al GUI para su analisis posterior.

-2º Enviar un mensaje al satélite para el inicio o la parada de envío de datos, según se le ordene desde la interfaz gráfica.


El código del receptor durante las versión 1 es el siguiente:
<details>

```
#include <SoftwareSerial.h>
// Configura los pines digitales 10 y 11
SoftwareSerial mySerial(10, 11); // RX, TX (azul, naranja)
void setup() {
   // Inicializa el puerto serie principal
   Serial.begin(9600);
   // Inicializa el puerto serie
   mySerial.begin(9600);
}
void loop() {
   char mensaje = Serial.read();
   if (mensaje == 'i' || mensaje == 'r'){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
      mySerial.println("i");
   } else if (mensaje == 'p'){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
      mySerial.println("p");
   }
   if (mySerial.available()) {//comprueba si hay datos por leer
      String data = mySerial.readString();//lectura datos
      Serial.print(data);//muestra los datos recibidos
   }
}
```
</details>

### 1.3 La GUI
La GUI, también llamada interfaz gráfica, se encarga de recibir los datos enviados por el receptor y de mostrarlos al usuario en forma de una gráfica en función del tiempo. Al mismo tiempo, esta se encarga de indicar el inicio o parada del proceso de lectura y recepción de datos.

El código de la gráfica es el siguiente:

<details>

```
#importar bibliotecas
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg 
from matplotlib.figure import Figure 
import serial
from tkinter import *
import threading
import time

ser = serial.Serial("/dev/ttyACM0",baudrate=9600, timeout = 1) # ComX en windows, substituir X por el que toque
puntosMAX = 100 #limite puntos que se muestran

dibujar = True #variable para actualizar el grafico
datostemp = [] #lista datos

#configuracion ventana i ejes
fig = Figure(figsize=(5, 4), dpi=100)
ax = fig.add_subplot(111)

def LeerDatos (): 
    global dibujar, datostemp #uso variabes gobales
    while True:
        try: #controlamos que se reciban bien los datos
            linea = ser.readline().decode('utf-8').strip() #leemos lo recibido
            if ":" in linea: #obtenemos los datos recibidos #comprobamos el formato
                TempHum = linea.split(":")
                Temp = float(TempHum[0])
                Hum = float(TempHum[1])
                print(f"Temp: {Temp} | Hum: {Hum}") #muestra en terminal los datos
                
                datostemp.append(Temp) #añade la temperatura a la lista de datos
                
                # Para tener la lista con los puntos especificados en puntosMAX
                if len(datostemp) > puntosMAX:
                    datostemp.pop(0) #elimina el dato mas antiguo
        except Exception as e:
            print(f"Error: {e}")
        time.sleep(0.1) #pausa

def ActualizarGrafico():
    global dibujar, datostemp
    if dibujar and len(datostemp) > 0:
        ax.clear() #limpia el grafico
        ax.plot(range(len(datostemp)),datostemp) #dibujo linea datos
        ax.set_title("Datos Temperatura")
        ax.set_ylabel("Temperatura")
        ax.set_xlabel("Tiempo")
        ax.set_xlim(0,puntosMAX)
        ax.set_ylim(15, 35) 
        canvas.draw() #actualiza la grafica

    window.after(100,ActualizarGrafico) #actualiza cada 100 milisegundos
    
threading.Thread(target=LeerDatos, daemon = True).start() #El daemon=True indica que son codigos que pueden no 
                                                          # considerarse acabados al cerrar el programa de python

def IniciarClick ():
    global dibujar
    dibujar = True
    ser.write("i".encode('utf-8')) #enviamos el mensaje de iniciar
def PararClick ():
    global dibujar
    dibujar = False
    ser.write("p".encode('utf-8')) #enviamos el mensaje de parar
def ReanudarClick ():
    global dibujar
    dibujar = True
    ser.write("r".encode('utf-8')) #enviamos el mensaje de reanudar
#configuracion de la ventana principal
window = Tk()
window.geometry("1200x800")
window.rowconfigure(0, weight=1)
window.rowconfigure(1, weight=2)
window.rowconfigure(2, weight=2)
window.columnconfigure(0, weight=1)
window.columnconfigure(1, weight=1)
window.columnconfigure(2, weight=1)
#configuracion titulo
tituloLabel = Label(window, text = "Mi programa", font=("Courier", 20, "italic"))
tituloLabel.grid(row=0, column=0, columnspan=3, padx=5, pady=5, sticky=N + S + E + W)

#configuracion botones interfaz
InicioButton = Button(window, text="Inicio", bg='green', fg="white",command=IniciarClick)
InicioButton.grid(row=2, column=0, padx=5, pady=5, sticky=N + S + E + W)
PararButton = Button(window, text="Parar", bg='red', fg="white", command = PararClick)
PararButton.grid(row=2, column=1, padx=5, pady=5, sticky=N + S + E + W)
ReanudarButton = Button(window, text="Reanudar", bg='yellow', fg="black", command = ReanudarClick)
ReanudarButton.grid(row=2, column=2, padx=5, pady=5, sticky=N + S + E + W)

#integra el grafico en la ventana
canvas = FigureCanvasTkAgg(fig, master=window)
canvas.get_tk_widget().grid(row=1, column=0, columnspan=3, padx=10, pady=10, sticky=N + S + E + W)

window.after(100,ActualizarGrafico) #llama a la funcion que actualiza el grafico

window.mainloop() #loop para matener la ventana principal abierta
```
</details>


## Version 2
Para la versión 2 hemos implementado alarmas dentro de la GUI, para un ensamblaje más rápido y eficiente y de esa manera poder verlo todo desde la pantalla sin tener que revisar los leds físicos y la pantalla mostrada por la GUI. Respecto al satélite, ahora cuenta con un sensor de distancia cuya señal será mostrada en una gráfica dinámica. Y ahora el usuario puede pinchar un botón el cual calculará la media de las últimas 10 temperaturas registradas.

<img width="400" height="400" alt="Imagen" src="v2.png" /> 

[![Video de la versión 2](https://img.youtube.com/vi/ery4VtAT7kw/hqdefault.jpg)](https://youtu.be/ery4VtAT7kw)

### 2.1 El Arduino satélite

Para esta versión el satélite es capaz de todo lo anterior mostrado en la V1, y ahora también de detectar distancias.

Las capacidades totales son:
<details>

-1º Leer datos de temperatura y humedad y enviarlos al receptor a 9600 baudens.

-2º Comprobar que dichas lecturas son correctas y reaccionar en su debido caso.

-3º Enviar o dejar de enviar los datos según el receptor, desde la interfaz gráfica, se lo ordene.

-4º Mostrarnos que funciona con un led a modo de heartbeat.

-5º Detectar distancias con un sensor de ultrasonidos.

</details>

El código del satélite durante las versión 2 es el siguiente:

<details>

```
#include <Servo.h>
#include <DHT.h>
#include <SoftwareSerial.h>

// Definir pines
const int trigPin = 6;
const int echoPin = 5;
const int servoPin = 3;
const int DHTPin = 2;

// Intervalos
const unsigned long intervalRAD = 50; // 50ms cada paso de angulo del servo
const unsigned long intervalHB = 3000; // Heartbeat cada 3s
unsigned long intervalDHT = 2000; // Intervalo modificable del DHT

// Variables de contadores
unsigned long LastRAD = 0;
unsigned long LastHB = 0; 
unsigned long LastDHT = 0;

// Variables del servo
int Angulo = 0;
int Direccion = 1; 
Servo myServo;

// Variables bool globales
bool SendRadar = false;
bool SendDHT = false;
bool calcularEnSatelite = false;

// Medias
float ultimos10Temp[10];
float limiteTempMedia;
int indiceTemp = 0;
int totalTemperaturas = 0;

int contadorMediasAltas = 0;
bool alarmaMediaActiva = false;

DHT dht(DHTPin,DHT11);
SoftwareSerial mySerial(10, 11);

void setup() {
  mySerial.begin(9600);
  
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  myServo.attach(servoPin);
  myServo.write(Angulo); 
  dht.begin();
}

void loop() {
  unsigned long Now = millis();
  SatComm();
  Heartbeat(Now);
  if (SendDHT){
    EnviarDHT(Now);
  }
  if (SendRadar){
    Radar(Now);
  }
}
void SatComm(){
  if (mySerial.available() > 0) {
    String cmd = mySerial.readStringUntil('\n');
    cmd.trim(); 
    if (cmd.length() >= 3) {
        char id = cmd.charAt(0);       // First char (2 or 6)
        if (id == '2') {
            char accion = cmd.charAt(2);
            if (accion == 'i') SendDHT = true;
            else if (accion == 'p') SendDHT = false;
        } 
        else if (id == '3') limiteTempMedia = cmd.substring(2).toFloat();
        if(id == '4'){
            char accion = cmd.charAt(2);
            if (accion == '1'){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
                calcularEnSatelite = true;
            } else if (accion == '0'){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
                calcularEnSatelite = false;
            }
        }
        else if (id == '6') {
            char accion = cmd.charAt(2);
            if (accion == 'i') SendRadar = true;
            else if (accion == 'p') SendRadar = false;
        } 
        else if (id == '7'){
            intervalDHT = cmd.substring(2).toInt();
        }
    }
  }
}
// Funciones del DHT
void EnviarDHT(unsigned long Now){
    if (Now - LastDHT >= intervalDHT) {
        LastDHT = Now;
        float h = dht.readHumidity();
        float t = dht.readTemperature();
        if (!isnan(h) && !isnan(t)){
            mySerial.print("2:"); 
            mySerial.print(t);
            mySerial.print(";");
            mySerial.println(h);
            if (calcularEnSatelite){
                ProcesarMediaSatelite(t);
            }
        }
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
        for (int i = 0; i < 10; i++) {
            suma += ultimos10Temp[i];
        }
        float mediaActual = suma / 10.0;

        mySerial.print("5:");
        mySerial.println(mediaActual);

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

// Funciones del Radar 
void Radar(unsigned long Now) {
    if (Now - LastRAD >= intervalRAD) {
        LastRAD = Now;
        
        Angulo += Direccion;
        
        if (Angulo >= 180) {
          Angulo = 180;
          Direccion = -1;
        } else if (Angulo <= 0) {
          Angulo = 0;
          Direccion = 1;
        }
        
        myServo.write(Angulo);
        EnviarRAD(Angulo);
    }
}

void Heartbeat(unsigned long Now) {
  if (Now - LastHB >= intervalHB) {
    LastHB = Now;
    Serial.println("1:");
  }
}

void EnviarRAD(int angulo) {
  float dist = getDistancia();
  mySerial.print("6:");
  mySerial.print(angulo);
  mySerial.print(";");
  mySerial.println(dist);
}

float getDistancia() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long echo = pulseIn(echoPin, HIGH, 25000); 
  
  if (echo == 0) {
    return 0;
  }
  return echo * 0.034 / 2;
}
```
</details>

### 2.2 El Arduino receptor

Capacidades del receptor:

<details>

-1º Recibir datos de temperatura y humedad y enviarlos al GUI para su analisis posterior.

-2º Enviar un mensaje al satélite para el inicio o la parada de envío de datos, según se le ordene desde la interfaz gráfica.

</details>

El código del receptor durante las versión 2 es el siguiente:

<details>

```
#include <SoftwareSerial.h>
// Variables globales
const unsigned long heartbeatLEDInterval = 1000;
const unsigned long SendErrorTHInterval = 750;
const unsigned long THErrorTimeout = 5000;
const unsigned long intervalRadar = 30;
const int heartbeatLED = 7;
const int ErrorTHLED = 8;

bool heartbeat = false;
bool SendTH = false;
bool actRadar = false;

unsigned long lastHeartbeatTurnOFF = 0;
unsigned long lastErrorTHRec = 0;
unsigned long lastValidTH = 0;
unsigned long lastErrorTH = 0;
unsigned long lastRadar = 0;

// Configura los pines digitales 10 y 11
SoftwareSerial mySerial(10, 11); // RX, TX (azul, naranja)

void setup() {
   // Inicializa el puerto serie principal
   Serial.begin(9600);
   // Inicializa el puerto serie
   mySerial.begin(9600);
   pinMode(heartbeatLED,OUTPUT);
   pinMode(ErrorTHLED,OUTPUT);
}
void loop(){
   unsigned long Now = millis();
   GroundCMDControl(); // Llama a la funcion que lee los comandos de la GUI de python
   if (mySerial.available()>0) {//comprueba si hay datos por leer
      String satFeed = mySerial.readStringUntil('\n');//lectura datos
      satFeed.trim();
      String ID = satFeed.substring(0,2);
      satFeed.remove(0,2);
      SatFeedControl(ID,satFeed,Now); // Llama a la funcion que se encarga de gestionar los datos (el feed) que viene del satelite
      if(SendTH){
         ErrorTHCheck(Now);
      }
   }
   if(heartbeat && (Now-lastHeartbeatTurnOFF >= heartbeatLEDInterval)){
      heartbeat = false;
      digitalWrite(heartbeatLED,LOW);
   }
}
void GroundCMDControl(){
   String GroundCMD = Serial.readStringUntil('\n');
   GroundCMD.trim();
   String ID = GroundCMD.substring(0,2);
   GroundCMD.remove(0,2);
   if (ID == "2:"){
      if (GroundCMD == "i"){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
         mySerial.println("2:i");
         SendTH = true;
      } else if (GroundCMD == "p"){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
         mySerial.println("2:p");
         SendTH = false;
      } else{
         mySerial.print(ID);
         mySerial.println(GroundCMD);
      }
   }
   if(ID == "3:" || ID == "4:" || ID == "7:"){
      mySerial.print(ID);
      mySerial.println(GroundCMD);
   }
   
   if (ID == "6:"){
      if (GroundCMD == "i"){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
         mySerial.println("6:i");
         actRadar = true;
      } else if (GroundCMD == "p"){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
         mySerial.println("6:p");
         actRadar = false;
      } else{
         mySerial.print(ID);
         mySerial.println(GroundCMD);
      }
   }
}
void SatFeedControl(String ID,String satFeed,unsigned long Now){ //Controla los datos (el feed) que llega del satelite 
   if(ID == "1:"){
      Serial.println(ID);
      heartbeat = true;
      digitalWrite(heartbeatLED,HIGH);
      lastHeartbeatTurnOFF = Now;
   }
   if((ID == "2:") && SendTH){
      Serial.print(ID);
      Serial.println(satFeed);//muestra los datos recibidos
      lastValidTH = Now;
   }
   if((ID == "5:") && SendTH){
      Serial.print(ID);
      Serial.println(satFeed);//muestra los datos recibidos
   }
   if((ID == "6:") && actRadar){
      Serial.print(ID);
      Serial.println(satFeed);//muestra los datos recibidos
      lastRadar = Now;
   }
}
void ErrorTHCheck(unsigned long Now){
   if(Now-lastValidTH >= THErrorTimeout){
      digitalWrite(ErrorTHLED,HIGH);
      if(Now-lastErrorTH >= SendErrorTHInterval){
         Serial.println("2:E");
         lastErrorTH = Now;
      }
   } else {
      digitalWrite(ErrorTHLED,LOW);
   }
}
```
</details>

### 2.3 La GUI

El usuario ahora puede ver una gráfica dinámica de la distancia que detecta el sensor de ultrasonido y seleccionar una temperatura la cual se debería considerar "alarmante" y dar un aviso. Además el usuario ahora tiene la capacidad de cambiar los colores de las gráficas de temperatura y humedad y radar. Y como punto adicional, el usuario puede cerrar o abrir el puerto serie desde la propia interfaz gráfica, para más libertad.

Su código es el siguiente:

<details>

```
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure
import customtkinter as ctk
import serial
import time
import threading 
import numpy as np
from matplotlib.ticker import ScalarFormatter

# Variables globales
puntosMax = 150
datosTemp = []
datosHum = []
datosRadar=[]
DHTStatus = False
HCSR04Status = False
ErrorSensorDHT = False
ser = None
serOpen = False
PORT = "COM3"
# Customización
# Diccionario de colores customizables
ColoresConfigurables = {
    "graficaBordes":"#FFFFFF",
    "graficaFondo":"#57636E",
    "colorLTemp": "#C72020",
    "colorLHum": "#2C2CAD",
    "colorLMedia": "#E67E22",
    "colorDHTBoton": "#64BF64",
    "colorUSOBoton": "#55E9E7",
    "colorRadar": "#56EC49"
}
# Diccionario con los titulos de los botones de cambio de color
BotonesModularesColor = {
    "graficaBordes":"Color de los bordes de la grafica",
    "graficaFondo":"Color del fondo de la grafica",
    "colorLTemp": "Color de la linea de temepratura",
    "colorLHum": "Color de la linea de humedad",
    "colorLMedia": "Color de la linea de media temp.",
    "colorDHTBoton": "Color del boton DHT",
    "colorUSOBoton": "Color del boton Ultrasonido",
    "colorRadar": "Color del radar"
}
CustomColoresOriginal = ColoresConfigurables.copy() # Si no se usa el copy el python diria que simplemente son la misma direccion de memoria y no nos quedariamos con los colores originales
ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")

#Contadores
ultimoHB = 0

# Diccionario de indicadores y alarmas
Indicadores = {}

#media temperatura
datosMediaTemp = []

calcular = "python"
limiteTempMedia = 30.0
alarmaLimiteMediaTemp = False
contadorMediasAltas = 0

#Gestión del puerto serie
def AbrirSerial():
    global ser, serOpen
    try:
        ser = serial.Serial(PORT,baudrate=9600,timeout=1)
        serOpen = True
    except:
        print("No se ha podido abrir el puerto serie")
        serOpen = False

def CerrarSerial():
    global ser, serOpen
    if serOpen:
        ser.close()
        serOpen = False

def CambiarPuertoSerie():
    global ser
    Dialogo = ctk.CTkInputDialog(text="Introduzca el puerto serie",title="Cambio puerto serie")
    try:
        PORT = Dialogo.get_input()
        ser.close()
        ser = serial.Serial(PORT,baudrate=9600,timeout=1)
    except:
        print("Puerto incorrecto")

#Grafica TH
GrafDHT = Figure(figsize=(5,4),dpi=100)
ax = GrafDHT.add_subplot(111)
GrafDHT.patch.set_facecolor("#242526")

# Grafica RADAR
GrafRadar = Figure(figsize=(5,4),dpi=130,layout="constrained")
ax_radar = GrafRadar.add_subplot(111, projection='polar')
GrafRadar.patch.set_facecolor("#242526")

#Funciones SatComm
def HeartbeatIndicator():
    global ultimoHB
    ultimoHB = time.time()

def SensorDHT(Datos):
    global datosTemp,datosHum,ErrorSensorDHT
    if Datos == "E":
        ErrorSensorDHT=True
    elif ";" in Datos:
        TempHum = Datos.split(";")
        Temp = float(TempHum[0])
        Hum = float(TempHum[1])
        print(f"Temp: {Temp} | Hum: {Hum}") #muestra en terminal los datos
        datosTemp.append(Temp) #añade la temperatura a la lista de datos
        datosHum.append(Hum) #añade la humedad a la lista de datos
        ErrorSensorDHT = False
    # Para tener la lista con los puntos especificados en puntosMAX
    if len(datosTemp) > puntosMax:
        datosTemp.pop(0) #elimina el dato mas antiguo
        datosHum.pop(0) 
    if calcular == "python":
            CalculoDatosTemp()
        
#para recibir la media calculada desde el satelite
def RecibirMediaSatelite(Datos):
    global datosMediaTemp
    try:
        mediaSat = float(Datos)
        datosMediaTemp.append(mediaSat)
        if len(datosMediaTemp) > puntosMax:
            datosMediaTemp.pop(0)
        AlarmaMediaTemp(mediaSat)
    except ValueError:
        pass

def RadarDatos(Datos):
    global datosRadar
    try:
        partes = Datos.split(";")
        angulo = float(partes[0])
        dist = float(partes[1])
        if dist == 0:
            dist = 0.1
        datosRadar.append((angulo, dist))
        
        if len(datosRadar) > 3:
            datosRadar.pop(0)
    except:
        pass

def LeerDatos ():
    global ErrorSensorDHT
    while serOpen:
        try: #controlamos que se reciban bien los datos
            linea = ser.readline().decode('utf-8').strip() #leemos lo recibido
            if ":" in linea: #obtenemos los datos recibidos #comprobamos el formato
                Comms = linea.split(":")
                id = int(Comms[0])
                Datos = str(Comms[1])
                if (id == 1):
                    HeartbeatIndicator()
                elif (id == 2):
                    SensorDHT(Datos)
                elif (id == 5):
                    RecibirMediaSatelite(Datos)
                elif (id == 6):
                    RadarDatos(Datos)
        except Exception as e:
            print(f"Error: {e}")
            time.sleep(0.1) #pausa
            
def AlarmaMediaTemp(media_actual): #alarma por si la media supera el limite
    global contadorMediasAltas, alarmaLimiteMediaTemp, limiteTempMedia
    if media_actual > limiteTempMedia:
        contadorMediasAltas += 1
        if contadorMediasAltas >= 3:
            alarmaLimiteMediaTemp = True
    else:
        contadorMediasAltas = 0
        alarmaLimiteMediaTemp = False
def CalculoDatosTemp(): #calcula la media de los 10 ultimos datos de temperatura recibidos
    global calcular
    if calcular == "python":
        if len(datosTemp) >= 10:
            ultimos_10 = datosTemp[-10:]
            media_calc = sum(ultimos_10) / 10
            datosMediaTemp.append(media_calc)

            AlarmaMediaTemp(media_calc)
    elif calcular == "satelite":
        pass

def cambiarLimiteTemp(choice): #cambiar el valor del limite de la temperatura media
    global limiteTempMedia
    limiteTempMedia = float(choice)
    
#Funcion que actualiza los datos de la grafica
def ActuGraf():
    global datosHum,datosTemp
    ax.clear() #limpia el grafico
    ax.set_facecolor(ColoresConfigurables["graficaFondo"])
    ax.plot(range(len(datosTemp)),datosTemp,color=ColoresConfigurables["colorLTemp"],label="Temperatura") #dibuja Temperatura
    ax.plot(range(len(datosHum)),datosHum,color=ColoresConfigurables["colorLHum"],label="Humedad") #dibuja Humedad
    #linea temperatura media en la grafica
    if len(datosMediaTemp) > 0:
        ax.plot(range(len(datosMediaTemp)), datosMediaTemp, color=ColoresConfigurables["colorLMedia"], label="Media Temp (10)")
    
    ax.legend()
    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax.set_title("Datos Temperatura y humedad",color=ColorBorde)
    ax.set_ylabel("Temperatura y humedad",color=ColorBorde)
    ax.set_xlabel("Tiempo",color=ColorBorde)
    ax.set_xlim(0,puntosMax)
    ax.tick_params(axis='both',which='both',color=ColorBorde,labelcolor=ColorBorde)
    for spine in ax.spines.values():
        spine.set_color(ColorBorde)
    ax.tick_params(axis='x', which='both', length=0, labelbottom=False)
    ax.set_ylim(10, 90)
    GraficaDHT.draw() #actualiza la grafica

def ActuRadar():
    ax_radar.clear()
    ax_radar.set_facecolor(ColoresConfigurables["graficaFondo"])
    
    if len(datosRadar) > 0:
        # Convert angles to radians for polar plot
        theta = np.deg2rad([d[0] for d in datosRadar])
        r = [d[1] for d in datosRadar]
        ax_radar.plot(theta, r, color=ColoresConfigurables["colorRadar"], linewidth=2)

    ax_radar.set_rscale('log')
    ax_radar.yaxis.set_major_formatter(ScalarFormatter())

    ax_radar.set_thetalim(0, np.pi) 
    ax_radar.set_xticks(np.deg2rad([30, 60, 90, 120, 150]))
    ax_radar.set_yticks([2, 10, 20, 50, 100, 200, 400])
    
    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax_radar.tick_params(axis='x', colors=ColoresConfigurables["colorRadar"], labelsize=9)
    ax_radar.tick_params(axis='y', colors=ColoresConfigurables["colorRadar"], labelsize=8)
    ax_radar.spines['polar'].set_color(ColoresConfigurables["colorRadar"])

    ax_radar.set_ylim(1,400)

    GrafRadar.tight_layout()
    
    GraficaRadar.draw()

# Funcion que actualiza la GUI
def RefreshGUI():
    ActuGraf() # Funcion que actualiza la grafica
    ActuRadar()
    # Configuracion cuadrados de las alarmas
    # El cuadrado se ha guardado como un objeto, para cambiar su informacion hay que usar la funcion de ".configure", en este caso cambia el color.
    # Los primeros if buscan si el sensor/heartbeat que queremos cambiar esta en el diccionario donde hemos guardado las referencias a los cuadrados.
    colorHB = "grey"
    colorDHT = "grey"
    colorAlarmaMediaTemp = "grey"
    if("Heartbeat" in Indicadores):
        if ((time.time() - ultimoHB) < 1.0):
            colorHB = "#4890D3"
    if("Sensor DHT" in Indicadores):
        if ErrorSensorDHT:
            colorDHT = "#EB3D3D"
    if("Alarma Media Temp" in Indicadores):
        if alarmaLimiteMediaTemp:
            colorAlarmaMediaTemp = "#EB3D3D"

    if len(datosMediaTemp) > 0:
        lblMediaTiempoReal.configure(text=f"Temp. Media Actual: {datosMediaTemp[-1]:.2f} °C")
    else:
        lblMediaTiempoReal.configure(text="Temp. Media Actual: Esperando datos...")
            
    # El .configure busca en el diccionario donde esta guardado lo que qqueremos cambiar, va a el objeto y le cambia el color.
    Indicadores["Heartbeat"].configure(fg_color=colorHB)
    Indicadores["Sensor DHT"].configure(fg_color=colorDHT)
    Indicadores["Alarma Media Temp"].configure(fg_color=colorAlarmaMediaTemp)
    IniBotonDHT.configure(fg_color=ColoresConfigurables["colorDHTBoton"])
    #InicioBotonUSO.configure(fg_color=ColoresConfigurables["colorUSOBoton"])
    window.after(25, RefreshGUI)

# Creación de Botones de cambio de color modulares
# Funcion modular que crea los botones
def BotonModular(master,variableColor):
    def FuncionBoton():
        global ColoresConfigurables
        DialogoColor = ctk.CTkInputDialog(text="Introduzca un color en formato hexadecimal XXXXXX",title="Color nuevo")
        ColorNuevo = DialogoColor.get_input()
        if not ColorNuevo:
            return
        if ColorNuevo:    
            try:
                int(ColorNuevo,16) # Comprueba que el color se pueda pasar a un entero de base 16, es decir, hexadecimal.
                if len(ColorNuevo)==6:
                    ColoresConfigurables[variableColor] = ColorNuevo
            except:
                print("Color no valido")

        if len(ColorNuevo)==6:
            ColorNuevo = f"#{ColorNuevo}"
            ColoresConfigurables[variableColor] = ColorNuevo
    BotonColor = ctk.CTkButton(master,text=BotonesModularesColor[variableColor],command=FuncionBoton,font=("Roboto",14),width=250)
    BotonColor.pack(fill='x',pady=5,padx=5)

# Funcion que hace la ventana de confi de colores
def ColorPopUp():
    ConfiColor = ctk.CTkToplevel(window)
    ConfiColor.title("Selección de colores")
    ConfiColor.geometry("500x400")
    def ColorReset():
        global ColoresConfigurables
        ColoresConfigurables = CustomColoresOriginal.copy()
        RefreshGUI()
    #Boton del Reset
    BotonReset = ctk.CTkButton(ConfiColor, text="Reset de colores",command=ColorReset,font=("Roboto",18),fg_color="#C0392B",hover_color="#962D22")
    BotonReset.pack(pady=15,padx=20,fill='x')
    #Frame Scrolleable con los botones
    ConfiColorScroll = ctk.CTkScrollableFrame(ConfiColor)
    ConfiColorScroll.pack(expand=True,fill="both",padx=20,pady=(0,20))
    BotonModular(ConfiColorScroll,"graficaBordes")
    BotonModular(ConfiColorScroll,"graficaFondo")
    BotonModular(ConfiColorScroll,"colorLTemp")
    BotonModular(ConfiColorScroll,"colorLHum")
    BotonModular(ConfiColorScroll, "colorLMedia")
    BotonModular(ConfiColorScroll,"colorDHTBoton")
    BotonModular(ConfiColorScroll,"colorUSOBoton")

# Funciones botones principales
def DHTStart():
    global DHTStatus
    if not serOpen:
        print("Puerto serie no abierto")
        return
    ser.write("2:i\n".encode('utf-8')) #enviamos el mensaje de iniciar
    DHTStatus = True

def DHTStop():
    global DHTStatus
    if not serOpen:
        print("Puerto serie no abierto")
        return
    ser.write("2:p\n".encode('utf-8')) #enviamos el mensaje de iniciar
    DHTStatus = False
def DHTConfig():
    DialogoIntervaloDHT = ctk.CTkInputDialog(text="Introduce intervalo de envío de 2000 a 10000 ms",title="Intervalo nuevo")
    if not serOpen:
        print("Puerto serie no abierto")
        return
    try:
        IntervaloNuevo = int(DialogoIntervaloDHT.get_input())
        if IntervaloNuevo > 2000 and IntervaloNuevo < 10000:
            ser.write(f"7:{IntervaloNuevo}\n".encode('utf-8'))
    except:
        print("Intervalo invalido")

def HCSR04Start():
    global HCSR04Status
    if not serOpen:
        print("Puerto serie no abierto")
        return
    ser.write("6:i\n".encode('utf-8')) #enviamos el mensaje de iniciar
    HCSR04Status = True

def HCSR04Stop():
    global HCSR04Status
    if not serOpen:
        print("Puerto serie no abierto")
        return
    ser.write("6:p\n".encode('utf-8')) #enviamos el mensaje de iniciar
    HCSR04Status = False

# Funcion para crear indicadores de sensores y el heartbeat de manera modular asi no hay que escribirlo muchas veces
def AgregarIndicador(nombre_texto):
    # Crear un contenedor para la fila (para que el texto y el cuadrado estén alineados)
    fila = ctk.CTkFrame(ScrollAlarmas, fg_color="transparent")
    fila.pack(side="left", padx=10, pady=5)
    
    # Etiqueta de texto
    lbl = ctk.CTkLabel(fila, text=nombre_texto, font=("Roboto", 13))
    lbl.pack(side="left", anchor="w")
    
    # Creacion del cuadrado, hay que tener en cuenta que "cuadrado" no es una variable si no una direccion de memoria
    cuadrado = ctk.CTkLabel(fila, text="", width=20, height=20, corner_radius=4, fg_color="grey")
    cuadrado.pack(side="right", padx=5)

    # Despues de crear el cuadrado, tenemos que poder cambiar el color, para eso hay que guardar donde esta el objeto en la memoria del ordenador
    # porque? Asi cuando queramos cambiar el color, solo hay que buscar donde esta guardado el objeto y al encontrarlo, usar funciones que permiten
    # cambiar 
    Indicadores[nombre_texto] = cuadrado

def SeleccionarPython():
    global calcular
    calcular = "python"
    datosMediaTemp.clear()
    if serOpen:
        ser.write("4:0\n".encode('utf-8'))

def SeleccionarSatelite():
    global calcular
    calcular = "satelite"
    datosMediaTemp.clear()
    if serOpen:
        ser.write("4:1\n".encode('utf-8'))

def actualizarLimite(event=None):
    global limiteTempMedia
    try:
        limiteTempMedia = float(entryLimiteTemp.get())
        if serOpen and calcular == "satelite": #cambiar el nuevo limite de temperatura en el arduino satelite
            ser.write(f"3:{limiteTempMedia}\n".encode('utf-8'))
    except ValueError:
        pass

# Try Abrir serial
AbrirSerial()

# Inicio del hilo de leer Datos
threading.Thread(target=LeerDatos, daemon = True).start() 
#El daemon=True indica que son codigos que pueden no considerarse acabados al cerrar el programa de python
# Como el hilo de LeerDatos es diferente al del hilo principal que gestiona la ventana, hay que separar funciones que actualicen el GUI de las que funcionan en el fondo para
# que no haya errores entre ellas

# GUI
window = ctk.CTk()
window.title("ControlSat")
window.geometry("1920x1080") # Tamaño de la ventana en pixeles
window.grid_rowconfigure(0,weight=0)
window.grid_rowconfigure(1,weight=1)
window.grid_rowconfigure(2,weight=4)
window.grid_rowconfigure(3,weight=1)
window.grid_columnconfigure(0,weight=1)

# Configuración parte de Arriba
# Marco Texto
MarcoArriba = ctk.CTkFrame(window, bg_color="transparent",height=50)
MarcoArriba.grid(row=0,column=0,sticky="nsew")
# Configuración del titulo
tituloLabel = ctk.CTkLabel(MarcoArriba, text="Sistema satelital",font=("Roboto",22))
tituloLabel.pack(expand=True)
# Boton colores
ColorPopUpBoton = ctk.CTkButton(MarcoArriba,text="⚙️",command=ColorPopUp,font=("Roboto",28),width=40,height=40,)
ColorPopUpBoton.place(relx=1.0,rely=0.5,anchor="e",x=-10)

#Alarmas
ScrollAlarmas = ctk.CTkScrollableFrame(window,orientation="horizontal",height=40)
ScrollAlarmas.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
# Llamar a la funcion que crea alarmas modularmente
AgregarIndicador("Heartbeat")
AgregarIndicador("Sensor DHT")
AgregarIndicador("Alarma Media Temp")

# Marco central
TabsMain = ctk.CTkTabview(window)
TabsMain.grid(row=2,column=0,padx=5,pady=5,sticky="nsew")
# Confi de las tabs
TabsMain.add("Grafica DHT")
TabsMain.add("Grafica HC-SR04")
TabsMain.set("Grafica DHT")

TabsMain.tab("Grafica DHT").columnconfigure(0,weight=1)
TabsMain.tab("Grafica DHT").rowconfigure(0,weight=2)
TabsMain.tab("Grafica DHT").rowconfigure(1,weight=1)

TabsMain.tab("Grafica HC-SR04").columnconfigure(0,weight=1)
TabsMain.tab("Grafica HC-SR04").rowconfigure(0,weight=2)
TabsMain.tab("Grafica HC-SR04").rowconfigure(1,weight=1)
# Marco de la grafica y de las medias
MarcoGraficaDHT = ctk.CTkFrame(TabsMain.tab("Grafica DHT"))
MarcoGraficaDHT.grid(row=0,column=0,sticky="nsew")
MarcoGraficaDHT.columnconfigure(0,weight=2)
MarcoGraficaDHT.columnconfigure(1,weight=1)
MarcoGraficaDHT.rowconfigure(0,weight=1)

# Marco de la grafica y de las medias
MarcoGraficaHCSR04 = ctk.CTkFrame(TabsMain.tab("Grafica HC-SR04"))
MarcoGraficaHCSR04.grid(row=0,column=0,sticky="nsew")
MarcoGraficaHCSR04.columnconfigure(0,weight=1)
MarcoGraficaHCSR04.rowconfigure(0,weight=2)
MarcoGraficaHCSR04.rowconfigure(1,weight=1)

# Grafica
GraficaDHT = FigureCanvasTkAgg(GrafDHT,master=MarcoGraficaDHT)
GraficaDHT.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

# Grafica
GraficaRadar = FigureCanvasTkAgg(GrafRadar,master=MarcoGraficaHCSR04)
GraficaRadar.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

#columna con valores temperatura Media:
frameDer_temp = ctk.CTkFrame(MarcoGraficaDHT)
frameDer_temp.grid(row=0, column=1, padx=5, pady=5, sticky="nsew")
frameDer_temp.rowconfigure(0, weight=0)
frameDer_temp.columnconfigure(0, weight=1)

titulotemp = ctk.CTkLabel(frameDer_temp, text="Configuración Media de Temp", font=("Roboto", 15))
titulotemp.pack(pady=(10, 15))

lblMetodoCalc = ctk.CTkLabel(frameDer_temp, text="Método de cálculo:", font=("Roboto", 14))
lblMetodoCalc.pack(pady=5)

boton_Python = ctk.CTkButton(frameDer_temp, text="Calcular en Python", command=SeleccionarPython, font=("Roboto", 16), fg_color="#2980B9", height=45)
boton_Python.pack(fill="x", padx=20, pady=8)

boton_Satelite = ctk.CTkButton(frameDer_temp, text="Calcular en Satélite", command=SeleccionarSatelite, font=("Roboto", 16), fg_color="#8E44AD", height=45)
boton_Satelite.pack(fill="x", padx=20, pady=8)

lblLimiteTexto = ctk.CTkLabel(frameDer_temp, text="Límite Temp Media:", font=("Roboto", 14))
lblLimiteTexto.pack(pady=(20, 5))

entryLimiteTemp = ctk.CTkEntry(frameDer_temp, font=("Roboto", 14))
entryLimiteTemp.insert(0, str(limiteTempMedia))
entryLimiteTemp.pack(fill="x", padx=20, pady=5)

# Vincular el evento de escritura o presionar Enter para actualizar el valor automáticamente
entryLimiteTemp.bind("<KeyRelease>", actualizarLimite)

lblMediaTiempoReal = ctk.CTkLabel(frameDer_temp, text="Temp. Media Actual: Esperando datos...", font=("Roboto", 14))
lblMediaTiempoReal.pack(pady=5)

#Marco superior de los botones
frame_botones = ctk.CTkFrame(TabsMain.tab("Grafica DHT"))
frame_botones.grid(row=1,column=0, columnspan=2, padx=20,pady=10,sticky="nsew")
frame_botones.rowconfigure(0,weight=0)
frame_botones.rowconfigure(1,weight=1)
frame_botones.columnconfigure(0,weight=2)
frame_botones.columnconfigure(1,weight=2)
frame_botones.columnconfigure(2,weight=1)
titulobotones = ctk.CTkLabel(frame_botones,text="Controles sensor DHT",font=("Roboto",15),anchor="w")
titulobotones.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

#Botones Marco Superior
IniBotonDHT = ctk.CTkButton(frame_botones,text="▶️",command=DHTStart, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonDHT.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonDHT = ctk.CTkButton(frame_botones,text="⏸️",command=DHTStop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonDHT.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")
BotonConfiDHT = ctk.CTkButton(frame_botones,text="⚙️",command=DHTConfig, font=("Roboto",50),text_color="black",)
BotonConfiDHT.grid(row=1,column=2,padx=5,pady=5,sticky="nsew")
#Marco inferior de los botones
frameInf_botones = ctk.CTkFrame(window)
frameInf_botones.grid(row=3,column=0,padx=20,pady=10,sticky="nsew")
frameInf_botones.rowconfigure(0,weight=0)
frameInf_botones.columnconfigure(0,weight=1)
frameInf_botones.columnconfigure(1,weight=1)

#Marco superior de los botones
frame_botones2 = ctk.CTkFrame(TabsMain.tab("Grafica HC-SR04"))
frame_botones2.grid(row=1,column=0, columnspan=2, padx=10,pady=10,sticky="nsew")
frame_botones2.rowconfigure(0,weight=0)
frame_botones2.rowconfigure(1,weight=1)
frame_botones2.columnconfigure(0,weight=2)
frame_botones2.columnconfigure(1,weight=2)
frame_botones2.columnconfigure(2,weight=1)
titulobotones2 = ctk.CTkLabel(frame_botones2,text="Controles sensor HCSR04",font=("Roboto",15),anchor="w")
titulobotones2.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

#Botones Marco Superior
IniBotonHCSR04 = ctk.CTkButton(frame_botones2,text="▶️",command=HCSR04Start, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonHCSR04.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonHCSR04 = ctk.CTkButton(frame_botones2,text="⏸️",command=HCSR04Stop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonHCSR04.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")
BotonConfiHCSR04 = ctk.CTkButton(frame_botones2,text="⚙️",command=DHTConfig, font=("Roboto",50),text_color="black",)
BotonConfiHCSR04.grid(row=1,column=2,padx=5,pady=5,sticky="nsew")

#Marco inferior de los botones
frameInf_botones = ctk.CTkFrame(window,height=20)
frameInf_botones.grid(row=3,column=0,padx=5,pady=5,sticky="nsew")
frameInf_botones.rowconfigure(0,weight=1)
frameInf_botones.columnconfigure(0,weight=1)
frameInf_botones.columnconfigure(1,weight=1)
frameInf_botones.columnconfigure(2,weight=0)

#Botones marco inferior
AbrirSerialBoton = ctk.CTkButton(frameInf_botones,text="Abrir Puerto serie",command=AbrirSerial, font=("Roboto",18))
AbrirSerialBoton.grid(row=0,column=0,padx=5,pady=1,sticky="nsew")
CerrarSerialBoton = ctk.CTkButton(frameInf_botones,text="Cerrar Puerto serie",command=CerrarSerial, font=("Roboto",18))
CerrarSerialBoton.grid(row=0,column=1,padx=5,pady=1,sticky="nsew")
CambiarPuertoSerieBoton = ctk.CTkButton(frameInf_botones,text="⚙️",command=CambiarPuertoSerie, font=("Roboto",30))
CambiarPuertoSerieBoton.grid(row=0,column=2,padx=5,pady=1,sticky="nsew")

def on_closing():
    CerrarSerial()
    window.destroy()
window.protocol("WM_DELETE_WINDOW", on_closing)

window.after(25,RefreshGUI) #llama a la funcion que hace que el grafico y las alarmas tengan la nueva informacion
window.mainloop()

```
</details>


## Version 3
Implementación del sistema de comunicaciones LoRa y de la simulación orbital 3D.

<img width="400" height="400" alt="Imagen" src="v3.png" /> 

[![Video de la versión 3](https://img.youtube.com/vi/V-ZoL8rIrK8/hqdefault.jpg)](https://www.youtube.com/watch?v=V-ZoL8rIrK8)

### 3.1 El Arduino satélite

Ahora el satélite también puede simular una órbita polar alrededor de la Tierra y tiene un chekcsum para asegurarse de la fiabilidad de los mensajes enviados.

Las capacidades totales son:
<details>

-1º Leer datos de temperatura y humedad y enviarlos al receptor a 9600 baudens.

-2º Comprobar que dichas lecturas son correctas y reaccionar en su debido caso.

-3º Enviar o dejar de enviar los datos según el receptor, desde la interfaz gráfica, se lo ordene.

-4º Mostrarnos que funciona con un led a modo de heartbeat.

-5º Detectar distancias con un sensor de ultrasonidos.

-6º Simular una órbita polar que pasa por Castelldefels.

-7º Calcular un checksum para asegurarse que ningún mensaje haya sido corrompido.


</details>


El código del satélite durante las versión 3 es el siguiente:

<details>

```
#include <SoftwareSerial.h>
#include <DHT.h>
// --- Satelite ---

#define DHTTYPE DHT11
#define DHTPIN 2

SoftwareSerial LoRa(10,11);

//HB
const unsigned long HBInterval = 3000;
unsigned long LastHB = 0;
//DHT
unsigned long DHTInterval = 2000;
unsigned long LastDHT = 0;
bool DHTRead = false;
float ultimos10Temp[10];
float limiteTempMedia;
int indiceTemp = 0;
int totalTemperaturas = 0;
bool calcularEnSatelite = false;
int contadorMediasAltas = 0;
bool alarmaMediaActiva = false;
//HCSR04 -- Ultrasonido
const int TrigPin = 6;
const int EchoPin = 5;
unsigned long RADInterval = 1000;
unsigned long LastRAD = 0;
bool RADAR = false;
int Angulo = 0;
int Direccion = 0;
// Orbita
#define DEG2GRAD (PI / 180.0)
const float MU = 398600.4418, RT = 6371.0, A = 6790.0, ECC = 0.0;
const float INC = 97.0 * DEG2GRAD, RA = 30 * DEG2GRAD, ARG = 10 * DEG2GRAD;
const float N = sqrt(MU / (A * A * A));
const float Escala_T = 30;
unsigned long epochMs = 0;
const unsigned long ORBInterval = 5000;
unsigned long LastOrbit = 0;
bool Orbita = false;
// Turn System
unsigned long turnTime = 0;   
bool myTurn = false;

const uint8_t maxData = 20;          // 20 * MSG_LEN = 720 bytes of static RAM
const uint8_t MSG_LEN = 36;          
uint8_t count = 0;
uint8_t head = 0;                    
const unsigned long TURN_TIMEOUT = 1000;

String GCMD;
char SatDataBuffer[maxData][MSG_LEN];   
String SatData;

DHT dht(DHTPIN,DHTTYPE);

// Funciones principales
void GCMDRead(){
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;
    if (c == '\n'){
      GCMD.trim();
      if (GCMD.length() > 0) GCMDProcessing(GCMD);   
      GCMD = "";
    } else {
      GCMD += c;
    }
  }
}

void GCMDProcessing(const String &CMD){  
  String ID = CMD.substring(0,2);
  String payload = CMD.substring(2);
  Serial.print("RX "); Serial.println(CMD);   // Debug
  if ((ID == "0:") && (payload == "EoT")){
    giveTurn(true, millis());         
  } else if (ID == "2:") {
    if (payload == "1") DHTRead = true;
    else if (payload == "0") DHTRead = false;
    else if ((payload.toInt() > 1000) && (payload.toInt() < 10000)) DHTInterval = payload.toInt();
  } else if (ID == "3:"){
    limiteTempMedia = payload.toFloat();   
  } else if (ID == "4:"){
    if (payload == "1") calcularEnSatelite = true;
    else if (payload == "0") calcularEnSatelite = false;
  }
  else if (ID == "6:"){
    if (payload == "1") RADAR = true;
    else if (payload == "0") RADAR = false;
  } else if (ID == "8:"){
    if (payload == "1") Orbita = true;
    else if (payload == "0") Orbita = false;
  }
}

void SATDownlink(){
  unsigned long start = millis();
  uint8_t sent = 0;
  while(count > 0){
    LoRa.println(SatDataBuffer[head]);           // pop = just advance the index
    head = (head + 1) % maxData;
    count--;
    sent++;
    if (millis()-start >= TURN_TIMEOUT) break;
  }
}
void DHTSensor(){
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)){
    if (((h > 0)&&(h<100))&&((t>-10)&&(t<60))){
      String mensaje = "2:" + String(t) + ";" + String(h);
      byte checksum = calcularChecksum(mensaje);
      String mensajeCheck = mensaje + ";" + checksum;
      SatDataQueue(mensajeCheck);
      if (calcularEnSatelite){
        ProcesarMediaSatelite(t);
      }
    } else {
      SatDataQueue("2:E");     
    }
  } else {
    SatDataQueue("2:E");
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
        for (int i = 0; i < 10; i++) {
            suma += ultimos10Temp[i];
        }
        float mediaActual = suma / 10.0;
        String mensaje = "5:" + String(mediaActual);   
        byte checksum = calcularChecksum(mensaje);
        SatDataQueue(mensaje + ";" + checksum);        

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
void EnviarRAD(int angulo) {
  digitalWrite(TrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(TrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(TrigPin, LOW);

  long echo = pulseIn(EchoPin, HIGH, 30000UL);   // 30 ms timeout (~5 m). Default is 1 s, which froze the whole loop

  float dist = echo * 0.034 / 2;
  String mensaje = "6:" + String(angulo) + ";" + String(dist);
  byte checksum = calcularChecksum(mensaje);
  String mensajeCheck = mensaje + ";" + checksum;
  SatDataQueue(mensajeCheck);
  //Serial.println("Send RADAR"); // Debug
}
void Radar() {
    Angulo += Direccion;

    if (Angulo >= 180) {
      Angulo = 180;
      Direccion = -1;
    } else if (Angulo <= 0) {
      Angulo = 0;
      Direccion = 1;
    }

    //myServo.write(Angulo);
    EnviarRAD(Angulo);
}
void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;                   
}
void SatDataQueue(const String &SensorData){
  Serial.println(SensorData); // Debug
  if (SensorData.length() == 0 || SensorData.length() >= MSG_LEN) return;   
  if (count < maxData){
    SensorData.toCharArray(SatDataBuffer[(head + count) % maxData], MSG_LEN);
    count++;
  }
}
// ---------- orbita ----------
float limpiarAngulo(float a){                  // mantiene el angulo entre -pi y pi
  a = fmod(a, 2.0*PI);
  if (a > PI) a -= 2.0 * PI;
  if (a < -PI) a += 2.0 * PI;
  return a;
}
float eqKeplerSolv(float M, float e){          // mates de la ecuacion de kepler por Newton-Raphson
  M = limpiarAngulo(M);
  float E = M + e * sin(M);
  for(int k = 0; k < 8; k++){
    E -= (E - e * sin(E) - M) / (1.0 - e * cos(E));
  }
  return E;
}

void calcOrbit(float t, float &x, float &y, float &z, float &r){
  float M = limpiarAngulo(N * t);
  float E = eqKeplerSolv(M, ECC);
  float nu = atan2(sqrt(1.0 - ECC*ECC) * sin(E), cos(E) - ECC);   // true anomaly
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

void datosOrbit(){
  float t = (millis() - epochMs) / 1000.0 * Escala_T;
  float x, y, z, r;
  calcOrbit(t, x, y, z, r);
  String mensaje = "8:" + String(x) + ";" + String(y) + ";" + String(z);
  byte checksum = calcularChecksum(mensaje);
  String mensajeCheck = mensaje + ";" + checksum; 
  SatDataQueue(mensajeCheck);   
}

byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
}
// Boot del Arduino
void setup() {
  Serial.begin(115200);               // Debugger
  LoRa.begin(9600);
  dht.begin();
  pinMode(TrigPin, OUTPUT);           
  pinMode(EchoPin, INPUT);            
  digitalWrite(TrigPin, LOW);
  turnTime = millis();
  LastHB   = millis();
  LastDHT  = millis();
}
void loop() {
  unsigned long loopStart = millis();

  if (!myTurn) GCMDRead();            
  if (myTurn) {                       
    SATDownlink();                    // Limpiar cola 
    LoRa.println("0:EoT");            // Handover
    giveTurn(false, millis());
  }

  if ((Orbita)&&(millis()-LastOrbit >= ORBInterval)){
    LastOrbit = millis();
    datosOrbit();
  }
  if ((DHTRead)&&(millis() - LastDHT >= DHTInterval)){
    LastDHT = millis();
    DHTSensor();
  }
  if ((RADAR)&&(millis() - LastRAD >= RADInterval)){
    LastRAD = millis();
    Radar();
  }
  if (millis() - LastHB >= HBInterval){
    SatDataQueue("1:");
    LastHB = millis();
  }
}
```
</details>

### 3.2 El Arduino receptor

El receptor ahora se comunica con el satélite a través de un sistema de comunicaciones a distancia LoRa.
También comprobará que se haya efectuado un checksum.

El código del receptor durante las versión 3 es el siguiente:

<details>

```
#include <SoftwareSerial.h>
// --- Ground station ---

SoftwareSerial LoRa(10,11);

unsigned long turnTime = 0;    
unsigned long lastRxMs = 0;    
bool myTurn = true;

const uint8_t maxCMD = 20;
uint8_t count = 0;

const unsigned long POLL_MS  = 500;
const unsigned long TURN_WATCHDOG = 2500;  

String GCMD;
String GCMDBuffer[maxCMD];
String SatData;

void GUICMDRead(){
  while(Serial.available() > 0){
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n'){
      GCMD.trim();
      if (GCMD.length() > 0 && count < maxCMD) GCMDBuffer[count++] = GCMD;
      GCMD = "";
    } else {
      GCMD += c;
    }
  }
}

void SATUplink(){
  while(count > 0){
    LoRa.println(GCMDBuffer[0]);
    for (uint8_t i = 1; i < count; i++) GCMDBuffer[i - 1] = GCMDBuffer[i];
    count--;
  }
}

void SATDownlink(){
  while(LoRa.available() > 0){
    char c = LoRa.read();
    if (c == '\r') continue;
    if (c == '\n'){
      SatData.trim();
      if(SatData.length() > 0) SATDataProcessing(SatData);
      SatData = "";
    } else {
      SatData += c;
    }
  }
}

bool checksumOK(const String &line, String &body){
  int idx = line.lastIndexOf(';');                       
  if (idx < 0) return false;                             
  String chk = line.substring(idx + 1);
  if (chk.length() == 0 || chk.length() > 3) return false;   
  for (unsigned int i = 0; i < chk.length(); i++){
    if (!isDigit(chk.charAt(i))) return false;           
  }
  body = line.substring(0, idx);                         
  long val = chk.toInt();
  if (val > 255) return false;                          
  return calcularChecksum(body) == (byte)val;            
}

void SATDataProcessing(String line){
  String ID = line.substring(0,2);
  String payload = line.substring(2);                    
  lastRxMs = millis();               
  if (ID == "1:"){                    // heartbeat
    Serial.println(line);             
  } else if ((ID == "0:") && (payload == "EoT")) {
    giveTurn(true, millis());         
    Serial.println("MyTurn");
  } else if ((ID == "2:") && (payload == "E")) {         
    Serial.println(line);
  } else if ((ID == "2:") || (ID == "5:") || (ID == "6:") || (ID == "8:")) {   // data frames carry a checksum
    String body;
    if (checksumOK(line, body)) {
      Serial.println(line);                              
    } else {
      Serial.print("CHK ERR "); Serial.println(line);    // Debug: corrupted frame dropped
    }
  }
}

void giveTurn(bool mine, unsigned long now){
  myTurn = mine;
  turnTime = now;
  lastRxMs = now;
}
byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
}
void setup() {
  Serial.begin(115200);
  LoRa.begin(9600);
  turnTime = millis();
  lastRxMs = turnTime;
}

void loop() {
  GUICMDRead();                       
  unsigned long now = millis();
  if (myTurn) {
    if (count > 0 || now - turnTime >= POLL_MS) {
      SATUplink();                    
      LoRa.println("0:EoT");          
      giveTurn(false, now);
    }
  } else {
    // Listen
    SATDownlink();
    unsigned long t = millis();
    if (t-lastRxMs >= TURN_WATCHDOG){
      SATUplink();
      LoRa.println("0:EoT");
      giveTurn(false,t);
      Serial.println("WDG");
    }
  }
}
```
</details>

### 3.3 La GUI

Ahora la GUI también puede mostrar una órbita polar calculada por el propio satélite.
Además ahora la GUI también recibirá el checksum del satélite. Adicionalmente se ha implementado un registro de eventos de la misión, que registrará cada botón oprimido o error ocurrido.

El código del la GUI durante las versión 3 es el siguiente:

<details>

```
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure
import customtkinter as ctk
import serial
import time
import threading
import numpy as np
from matplotlib.ticker import ScalarFormatter
from datetime import datetime
import os
from tkinter import messagebox

fichero_eventos = "registro_eventos.txt"

# Variables globales
puntosMax = 150
datosTemp = []
datosHum = []
datosRadar=[]
datosOrbita = []
puntosOrb = 50
DHTStatus = False
HCSR04Status = False
ErrorSensorDHT = False
GrafDHTDirty = True
GrafRADARDirty = True
GrafOrbitalDirty = True
orbitaNew = False
ser = None
serOpen = False
port = "/dev/ttyACM1"
#Orbitas
mu = 398600.4418 # en km^3/s^2
RT = 6371.0 # en km
a = 6790.0 # semieje mayor
e = 0.0 # Eccentricidad
INC = np.radians(97)
RA = np.radians(30)
ARG = np.radians(10)
# Customización
# Diccionario de colores customizables
ColoresConfigurables = {
    "graficaBordes":"#FFFFFF",
    "graficaFondo":"#57636E",
    "colorLTemp": "#C72020",
    "colorLHum": "#2C2CAD",
    "colorLMedia": "#E67E22",
    "colorDHTBoton": "#64BF64",
    "colorUSOBoton": "#55E9E7",
    "colorRadar": "#56EC49"
}
# Diccionario con los titulos de los botones de cambio de color
BotonesModularesColor = {
    "graficaBordes":"Color de los bordes de la grafica",
    "graficaFondo":"Color del fondo de la grafica",
    "colorLTemp": "Color de la linea de temepratura",
    "colorLHum": "Color de la linea de humedad",
    "colorLMedia": "Color de la linea de media temp.",
    "colorDHTBoton": "Color del boton DHT",
    "colorUSOBoton": "Color del boton Ultrasonido",
    "colorRadar": "Color del radar"
}
CustomColoresOriginal = ColoresConfigurables.copy() # Si no se usa el copy el python diria que simplemente son la misma direccion de memoria y no nos quedariamos con los colores originales
ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")

#Contadores
ultimoHB = 0

# Diccionario de indicadores y alarmas
Indicadores = {}

#media temperatura
datosMediaTemp = []

calcular = "python"
limiteTempMedia = 30.0
alarmaLimiteMediaTemp = False
contadorMediasAltas = 0

#Gestión del puerto serie
def AbrirSerial():
    global ser, serOpen
    try:
        ser = serial.Serial(port,baudrate=115200,timeout=1)
        serOpen = True
        messagebox.showinfo("Puerto serie",f"Puerto {port} abierto")
    except:
        print("No se ha podido abrir el puerto serie")
        serOpen = False

def CerrarSerial():
    global ser, serOpen
    if serOpen:
        ser.close()
        serOpen = False
        messagebox.showinfo("Puerto serie",f"Puerto {port} cerrado")

def CambiarPuertoSerie():
    global ser
    Dialogo = ctk.CTkInputDialog(text="Introduzca el puerto serie",title="Cambio puerto serie")
    try:
        port = Dialogo.get_input()
        ser.close()
        ser = serial.Serial(port,baudrate=115200,timeout=1)
    except:
        print("Puerto incorrecto")

#Grafica TH
GrafDHT = Figure(figsize=(5,4),dpi=100)
ax = GrafDHT.add_subplot(111)
GrafDHT.patch.set_facecolor("#242526")

# Grafica RADAR
GrafRadar = Figure(figsize=(5,4),dpi=130,layout="constrained")
ax_radar = GrafRadar.add_subplot(111, projection='polar')
GrafRadar.patch.set_facecolor("#242526")

# Grafica Orbita
GrafOrbital = Figure(figsize=(6,6),dpi=100)
ax_Orb = GrafOrbital.add_subplot(111,projection="3d")
GrafOrbital.patch.set_facecolor("#242526")
ax_Orb.patch.set_facecolor("#242526")

# Dibujo de la tierra
u = np.linspace(0,2*np.pi,32)
v = np.linspace(0,np.pi,16)
XT = np.outer(np.cos(u),np.sin(v))
YT = np.outer(np.sin(u), np.sin(v))
ZT = np.outer(np.ones(np.size(u)),np.cos(v))
ax_Orb.plot_surface(XT,YT,ZT,facecolor="#57636E",edgecolor="none",alpha=0.6,zorder=1)

E = np.linspace(0,2*np.pi,500,endpoint="false")
r_ano = a * (1 - e * np.cos(E))
nu = np.arctan2(np.sqrt(1-e**2)*np.sin(E), np.cos(E)-e)
xo = r_ano * np.cos(nu)
yo = r_ano * np.sin(nu)

x1 = xo * np.cos(ARG) - yo * np.sin(ARG)
y1 = xo * np.sin(ARG) + yo * np.cos(ARG)
y2 = y1 * np.cos(INC)
z2 = y1 * np.sin(INC)
X_ano = x1 * np.cos(RA) - y2 * np.sin(RA)
Y_ano = x1 * np.sin(RA) + y2 * np.cos(RA)
Z_ano = z2

LineaOrbFrente, = ax_Orb.plot(X_ano / RT,Y_ano / RT,Z_ano / RT, color="#56EC49",linewidth=2,zorder=2)
# Pos del sat
Marcador, = ax_Orb.plot([],[],[],'o',markersize=8,color="#E67E22",zorder=3)

ax_Orb.set_xlim(-1.35,1.35)
ax_Orb.set_ylim(-1.35,1.35)
ax_Orb.set_zlim(-1.35,1.35)
ax_Orb.set_box_aspect([1,1,1])
ax_Orb.view_init(elev=25,azim=35)
ax_Orb.set_xlabel("x RT")
ax_Orb.set_ylabel("y RT")
ax_Orb.set_zlabel("z RT")
GrafOrbital.tight_layout()

#Funciones SatComm
def HeartbeatIndicator():
    global ultimoHB
    ultimoHB = time.time()

def SensorDHT(Datos):
    global datosTemp,datosHum,ErrorSensorDHT, GrafDHTDirty
    if Datos == "E":
        ErrorSensorDHT=True
    elif ";" in Datos:
        TempHum = Datos.split(";")
        Temp = float(TempHum[0])
        Hum = float(TempHum[1])
        print(f"Temp: {Temp} | Hum: {Hum}") #muestra en terminal los datos
        datosTemp.append(Temp) #añade la temperatura a la lista de datos
        datosHum.append(Hum) #añade la humedad a la lista de datos
        ErrorSensorDHT = False
        GrafDHTDirty = True
    # Para tener la lista con los puntos especificados en puntosMAX
    if len(datosTemp) > puntosMax:
        datosTemp.pop(0) #elimina el dato mas antiguo
        datosHum.pop(0)
    if calcular == "python":
            CalculoDatosTemp()

#para recibir la media calculada desde el satelite
def RecibirMediaSatelite(Datos):
    global datosMediaTemp, GrafDHTDirty
    try:
        mediaSat = float(Datos)
        datosMediaTemp.append(mediaSat)
        if len(datosMediaTemp) > puntosMax:
            datosMediaTemp.pop(0)
        AlarmaMediaTemp(mediaSat)
        GrafDHTDirty = True
    except ValueError:
        pass

def RadarDatos(Datos):
    global datosRadar,GrafRADARDirty
    try:
        partes = Datos.split(";")
        angulo = float(partes[0])
        dist = float(partes[1])
        print(f"Angulo: {angulo} | Distancia {dist}")
        if dist == 0:
            dist = 0.1
        datosRadar.append((angulo, dist))
        GrafRADARDirty = True
        if len(datosRadar) > 3:
            datosRadar.pop(0)
    except:
        pass
def datosOrb(Datos):
    global datosOrbita, orbitaNew, GrafOrbitalDirty
    try:
        x,y,z = Datos.split(";")
        x = float(x); y = float(y); z = float(z)
        datosOrbita.append((x,y,z))
        if len(datosOrbita) > puntosOrb:
            datosOrbita.pop(0)
        orbitaNew=True
        GrafOrbitalDirty = True
    except Exception as e:
        print(f"Error orbita{e}")
def calcularChecksum(frase):
    return sum(ord(c) for c in frase)%256
def LeerDatos ():
    while serOpen:
        try: #controlamos que se reciban bien los datos
            linea = ser.readline().decode('utf-8').strip() #leemos lo recibido
            if ":" in linea: #obtenemos los datos recibidos #comprobamos el formato
                Comms = linea.split(":",1)
                id = int(Comms[0])
                Datos = str(Comms[1])
                if id != 1 and Datos and not (id == 2 and Datos == "E"):
                    if ";" not in Datos:
                        print(f"Checksum no encontrado en mensaje id {id}")
                        continue
                    payload, _, checksum_str = linea.rpartition(";")
                    try:
                        checksum_recibido = int(checksum_str)
                    except ValueError:
                        print(f"Checksum invalido en mensaje id {id}")
                        continue
                    if calcularChecksum(payload) != checksum_recibido:
                        print(f"Checksum incorrecto en mensaje id {id}")
                        continue
                    Datos = payload.split(":",1)[1]
                if (id == 1):
                    HeartbeatIndicator()
                elif (id == 2):
                    SensorDHT(Datos)
                elif (id == 5):
                    RecibirMediaSatelite(Datos)
                elif (id == 6):
                    RadarDatos(Datos)
                elif (id == 8):
                    datosOrb(Datos)
        except Exception as e:
            print(f"Error: {e}")
            time.sleep(0.1) #pausa

def AlarmaMediaTemp(media_actual): #alarma por si la media supera el limite
    global contadorMediasAltas, alarmaLimiteMediaTemp, limiteTempMedia
    if media_actual > limiteTempMedia:
        contadorMediasAltas += 1
        if contadorMediasAltas >= 3:
            alarmaLimiteMediaTemp = True
    else:
        contadorMediasAltas = 0
        alarmaLimiteMediaTemp = False
def CalculoDatosTemp(): #calcula la media de los 10 ultimos datos de temperatura recibidos
    global calcular
    if calcular == "python":
        if len(datosTemp) >= 10:
            ultimos_10 = datosTemp[-10:]
            media_calc = sum(ultimos_10) / 10
            datosMediaTemp.append(media_calc)

            AlarmaMediaTemp(media_calc)
    elif calcular == "satelite":
        pass

def cambiarLimiteTemp(choice): #cambiar el valor del limite de la temperatura media
    global limiteTempMedia
    limiteTempMedia = float(choice)

#Funcion que actualiza los datos de la grafica
def ActuGraf():
    global datosHum,datosTemp
    ax.clear() #limpia el grafico
    ax.set_facecolor(ColoresConfigurables["graficaFondo"])
    ax.plot(range(len(datosTemp)),datosTemp,color=ColoresConfigurables["colorLTemp"],label="Temperatura") #dibuja Temperatura
    ax.plot(range(len(datosHum)),datosHum,color=ColoresConfigurables["colorLHum"],label="Humedad") #dibuja Humedad
    #linea temperatura media en la grafica
    if len(datosMediaTemp) > 0:
        ax.plot(range(len(datosMediaTemp)), datosMediaTemp, color=ColoresConfigurables["colorLMedia"], label="Media Temp (10)")

    ax.legend()
    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax.set_title("Datos Temperatura y humedad",color=ColorBorde)
    ax.set_ylabel("Temperatura y humedad",color=ColorBorde)
    ax.set_xlabel("Tiempo",color=ColorBorde)
    ax.set_xlim(0,puntosMax)
    ax.tick_params(axis='both',which='both',color=ColorBorde,labelcolor=ColorBorde)
    for spine in ax.spines.values():
        spine.set_color(ColorBorde)
    ax.tick_params(axis='x', which='both', length=0, labelbottom=False)
    ax.set_ylim(10, 90)
    GraficaDHT.draw() #actualiza la grafica

def ActuRadar():
    ax_radar.clear()
    ax_radar.set_facecolor(ColoresConfigurables["graficaFondo"])

    if len(datosRadar) > 0:
        # Convert angles to radians for polar plot
        theta = np.deg2rad([d[0] for d in datosRadar])
        r = [d[1] for d in datosRadar]
        ax_radar.plot(theta, r, color=ColoresConfigurables["colorRadar"], linewidth=2)

    ax_radar.set_rscale('log')
    ax_radar.yaxis.set_major_formatter(ScalarFormatter())

    ax_radar.set_thetalim(0, np.pi)
    ax_radar.set_xticks(np.deg2rad([30, 60, 90, 120, 150]))
    ax_radar.set_yticks([2, 10, 20, 50, 100, 200, 400])

    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax_radar.tick_params(axis='x', colors=ColoresConfigurables["colorRadar"], labelsize=9)
    ax_radar.tick_params(axis='y', colors=ColoresConfigurables["colorRadar"], labelsize=8)
    ax_radar.spines['polar'].set_color(ColoresConfigurables["colorRadar"])

    ax_radar.set_ylim(1,400)

    GrafRadar.tight_layout()

    GraficaRadar.draw()

def ActuOrbita():
    global orbitaNew
    if not orbitaNew or len (datosOrbita) == 0:
        return
    if TabsMain.get() != "Grafica Orbital":
        return
    orbitaNew = False
    x,y,z = datosOrbita[-1]
    Marcador.set_data([x / RT],[y / RT])
    Marcador.set_3d_properties([z / RT])
    GraficaOrbital.draw()

# Funcion que actualiza la GUI
def RefreshGUI():
    global GrafDHTDirty, GrafRADARDirty, GrafOrbitalDirty
    if GrafDHTDirty:
        try:
            ActuGraf() # Funcion que actualiza la grafica
            GrafDHTDirty = False
        except:
            print("Error Actu Graf DHT")
    if GrafRADARDirty:
        try:
            ActuRadar()
            GrafRADARDirty = False
        except:
            print("Error RADAR")
    if GrafOrbitalDirty:
        try:
            ActuOrbita()
            GrafOrbitalDirty = False
        except:
            print("Error orbita")
    # Configuracion cuadrados de las alarmas
    # El cuadrado se ha guardado como un objeto, para cambiar su informacion hay que usar la funcion de ".configure", en este caso cambia el color.
    # Los primeros if buscan si el sensor/heartbeat que queremos cambiar esta en el diccionario donde hemos guardado las referencias a los cuadrados.
    colorHB = "grey"
    colorDHT = "grey"
    colorAlarmaMediaTemp = "grey"
    if("Heartbeat" in Indicadores) and ((time.time() - ultimoHB) < 1.0):
            colorHB = "#4890D3"
    if("Sensor DHT" in Indicadores) and ErrorSensorDHT:
            colorDHT = "#EB3D3D"
    if("Alarma Media Temp" in Indicadores) and alarmaLimiteMediaTemp:
            colorAlarmaMediaTemp = "#EB3D3D"

    if len(datosMediaTemp) > 0:
        lblMediaTiempoReal.configure(text=f"Temp. Media Actual: {datosMediaTemp[-1]:.2f} °C")
    else:
        lblMediaTiempoReal.configure(text="Temp. Media Actual: Esperando datos...")

    # El .configure busca en el diccionario donde esta guardado lo que qqueremos cambiar, va a el objeto y le cambia el color.
    Indicadores["Heartbeat"].configure(fg_color=colorHB)
    Indicadores["Sensor DHT"].configure(fg_color=colorDHT)
    Indicadores["Alarma Media Temp"].configure(fg_color=colorAlarmaMediaTemp)
    IniBotonDHT.configure(fg_color=ColoresConfigurables["colorDHTBoton"])
    #InicioBotonUSO.configure(fg_color=ColoresConfigurables["colorUSOBoton"])
    window.after(25, RefreshGUI)

# Creación de Botones de cambio de color modulares
# Funcion modular que crea los botones
def BotonModular(master,variableColor):
    def FuncionBoton():
        global ColoresConfigurables
        DialogoColor = ctk.CTkInputDialog(text="Introduzca un color en formato hexadecimal XXXXXX",title="Color nuevo")
        ColorNuevo = DialogoColor.get_input()
        if not ColorNuevo:
            return
        if ColorNuevo:
            try:
                int(ColorNuevo,16) # Comprueba que el color se pueda pasar a un entero de base 16, es decir, hexadecimal.
                if len(ColorNuevo)==6:
                    ColoresConfigurables[variableColor] = ColorNuevo
                else:
                    messagebox.showerror("Error","EL codigo hexadecimal tiene que tener 6 caracteres")
            except:
                print("Color no valido")
                messagebox.showerror("Error","Color no valido")

        if len(ColorNuevo)==6:
            ColorNuevo = f"#{ColorNuevo}"
            ColoresConfigurables[variableColor] = ColorNuevo
    BotonColor = ctk.CTkButton(master,text=BotonesModularesColor[variableColor],command=FuncionBoton,font=("Roboto",14),width=250)
    BotonColor.pack(fill='x',pady=5,padx=5)

# Funcion que hace la ventana de confi de colores
def ColorPopUp():
    ConfiColor = ctk.CTkToplevel(window)
    ConfiColor.title("Selección de colores")
    ConfiColor.geometry("500x400")
    def ColorReset():
        global ColoresConfigurables
        ColoresConfigurables = CustomColoresOriginal.copy()
        RefreshGUI()
    #Boton del Reset
    BotonReset = ctk.CTkButton(ConfiColor, text="Reset de colores",command=ColorReset,font=("Roboto",18),fg_color="#C0392B",hover_color="#962D22")
    BotonReset.pack(pady=15,padx=20,fill='x')
    #Frame Scrolleable con los botones
    ConfiColorScroll = ctk.CTkScrollableFrame(ConfiColor)
    ConfiColorScroll.pack(expand=True,fill="both",padx=20,pady=(0,20))
    BotonModular(ConfiColorScroll,"graficaBordes")
    BotonModular(ConfiColorScroll,"graficaFondo")
    BotonModular(ConfiColorScroll,"colorLTemp")
    BotonModular(ConfiColorScroll,"colorLHum")
    BotonModular(ConfiColorScroll, "colorLMedia")
    BotonModular(ConfiColorScroll,"colorDHTBoton")
    BotonModular(ConfiColorScroll,"colorUSOBoton")

# Funciones botones principales
def DHTStart():
    global DHTStatus
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("2:1\n".encode('utf-8')) #enviamos el mensaje de iniciar
    DHTStatus = True

def DHTStop():
    global DHTStatus
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("2:0\n".encode('utf-8')) #enviamos el mensaje de iniciar
    DHTStatus = False

def DHTConfig():
    DialogoIntervaloDHT = ctk.CTkInputDialog(text="Introduce intervalo de envío de 2000 a 10000 ms",title="Intervalo nuevo")
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    try:
        IntervaloNuevo = int(DialogoIntervaloDHT.get_input())
        if IntervaloNuevo > 2000 and IntervaloNuevo < 10000:
            ser.write(f"7:{IntervaloNuevo}\n".encode('utf-8'))
    except:
        print("Intervalo invalido")

def HCSR04Start():
    global HCSR04Status
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("6:1\n".encode('utf-8')) #enviamos el mensaje de iniciar
    HCSR04Status = True

def HCSR04Stop():
    global HCSR04Status
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("6:0\n".encode('utf-8')) #enviamos el mensaje de iniciar
    HCSR04Status = False

def OrbitaStart():
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("8:1\n".encode('utf-8')) #enviamos el mensaje de iniciar

def OrbitaStop():
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("8:0\n".encode('utf-8')) #enviamos el mensaje de iniciar

# Funcion para crear indicadores de sensores y el heartbeat de manera modular asi no hay que escribirlo muchas veces
def AgregarIndicador(nombre_texto):
    # Crear un contenedor para la fila (para que el texto y el cuadrado estén alineados)
    fila = ctk.CTkFrame(ScrollAlarmas, fg_color="transparent")
    fila.pack(side="left", padx=10, pady=5)

    # Etiqueta de texto
    lbl = ctk.CTkLabel(fila, text=nombre_texto, font=("Roboto", 13))
    lbl.pack(side="left", anchor="w")

    # Creacion del cuadrado, hay que tener en cuenta que "cuadrado" no es una variable si no una direccion de memoria
    cuadrado = ctk.CTkLabel(fila, text="", width=20, height=20, corner_radius=4, fg_color="grey")
    cuadrado.pack(side="right", padx=5)

    # Despues de crear el cuadrado, tenemos que poder cambiar el color, para eso hay que guardar donde esta el objeto en la memoria del ordenador
    # porque? Asi cuando queramos cambiar el color, solo hay que buscar donde esta guardado el objeto y al encontrarlo, usar funciones que permiten
    # cambiar
    Indicadores[nombre_texto] = cuadrado

def SeleccionarPython():
    global calcular
    calcular = "python"
    datosMediaTemp.clear()
    if serOpen:
        ser.write("4:0\n".encode('utf-8'))

def SeleccionarSatelite():
    global calcular
    calcular = "satelite"
    datosMediaTemp.clear()
    if serOpen:
        ser.write("4:1\n".encode('utf-8'))

def actualizarLimite(event=None):
    global limiteTempMedia
    try:
        limiteTempMedia = float(entryLimiteTemp.get())
        if serOpen and calcular == "satelite": #cambiar el nuevo limite de temperatura en el arduino satelite
            ser.write(f"3:{limiteTempMedia}\n".encode('utf-8'))
    except ValueError:
        pass

def RegistrarEvento(tipo,descripcion):
    hora = datetime.now()
    linea = f"[{hora}] | [{tipo.upper()}] | {descripcion}\n"
    try:
        with open(fichero_eventos,"a",encoding="utf-8") as f:
            f.write(linea)
        try:
            ActualizarVisorEventos()
        except:
            pass
        return True
    except Exception as e:
        print(f"Error al guardar evento:{e}")
        return False

def LimpiarFicheroEventos():
    try:
        with open(fichero_eventos,"w",encoding="utf-8") as f:
            f.write(
                f"[{datetime.now()}] | [SISTEMA] | Registro limpiado por el usuario\n"
            )
        ActualizarVisorEventos()
        lblEstadoObservacion.configure(text="Fichero limpiado con exito",textcolor="#3498D8")
        messagebox.showinfo("Exito","El fichero se ha limpiado")
    except Exception as e:
        lblEstadoObservacion.configure(text="Error al limpiar el fichero.",textcolor="#E74C3C")
        messagebox.showerror("Error",f"No se pudo limpiar el fichero: {e}")

def CargarEventos(filtro_tipo="Todos",filtro_texto=""):
    if not os.path.exists(fichero_eventos):
        return []
    eventos = []
    try:
        with open(fichero_eventos,"r",encoding="utf-8") as f:
            for linea in f:
                linea_limpia = linea.strip()
                if not linea_limpia:
                    continue
                if (filtro_tipo != "Todos") and f"[{filtro_tipo.upper()}]" not in linea_limpia:
                    continue
                if filtro_texto and filtro_texto.lower() not in linea_limpia.lower():
                    continue
                eventos.append(linea_limpia)
    except Exception as e:
        print(f"Error al leer eventos: {e}")
    return eventos

# Try Abrir serial
AbrirSerial()

# Inicio del hilo de leer Datos
threading.Thread(target=LeerDatos, daemon = True).start()
#El daemon=True indica que son codigos que pueden no considerarse acabados al cerrar el programa de python
# Como el hilo de LeerDatos es diferente al del hilo principal que gestiona la ventana, hay que separar funciones que actualicen el GUI de las que funcionan en el fondo para
# que no haya errores entre ellas

# GUI
window = ctk.CTk()
window.title("ControlSat")
window.geometry("1920x1080") # Tamaño de la ventana en pixeles
window.grid_rowconfigure(0,weight=0)
window.grid_rowconfigure(1,weight=1)
window.grid_rowconfigure(2,weight=4)
window.grid_rowconfigure(3,weight=1)
window.grid_columnconfigure(0,weight=1)

# Configuración parte de Arriba
# Marco Texto
MarcoArriba = ctk.CTkFrame(window, bg_color="transparent",height=50)
MarcoArriba.grid(row=0,column=0,sticky="nsew")
# Configuración del titulo
tituloLabel = ctk.CTkLabel(MarcoArriba, text="Sistema satelital",font=("Roboto",22))
tituloLabel.pack(expand=True)
# Boton colores
ColorPopUpBoton = ctk.CTkButton(MarcoArriba,text="⚙️",command=ColorPopUp,font=("Roboto",28),width=40,height=40,)
ColorPopUpBoton.place(relx=1.0,rely=0.5,anchor="e",x=-10)

#Alarmas
ScrollAlarmas = ctk.CTkScrollableFrame(window,orientation="horizontal",height=40)
ScrollAlarmas.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
# Llamar a la funcion que crea alarmas modularmente
AgregarIndicador("Heartbeat")
AgregarIndicador("Sensor DHT")
AgregarIndicador("Alarma Media Temp")

# Marco central
TabsMain = ctk.CTkTabview(window)
TabsMain.grid(row=2,column=0,padx=5,pady=5,sticky="nsew")
# Confi de las tabs
TabsMain.add("Grafica DHT")
TabsMain.add("Grafica HC-SR04")
TabsMain.add("Grafica Orbital")
TabsMain.add("Registro de Eventos")
TabsMain.set("Grafica DHT")

TabsMain.tab("Grafica DHT").columnconfigure(0,weight=1)
TabsMain.tab("Grafica DHT").rowconfigure(0,weight=2)
TabsMain.tab("Grafica DHT").rowconfigure(1,weight=1)

TabsMain.tab("Grafica HC-SR04").columnconfigure(0,weight=1)
TabsMain.tab("Grafica HC-SR04").rowconfigure(0,weight=2)
TabsMain.tab("Grafica HC-SR04").rowconfigure(1,weight=1)

TabsMain.tab("Grafica Orbital").columnconfigure(0,weight=1)
TabsMain.tab("Grafica Orbital").rowconfigure(0,weight=2)
TabsMain.tab("Grafica Orbital").rowconfigure(1,weight=1)

TabsMain.tab("Registro de Eventos").columnconfigure(0,weight=1)
TabsMain.tab("Registro de Eventos").columnconfigure(1,weight=2)
TabsMain.tab("Registro de Eventos").rowconfigure(0,weight=1)

# Marco de la grafica DHT y de las medias
MarcoGraficaDHT = ctk.CTkFrame(TabsMain.tab("Grafica DHT"))
MarcoGraficaDHT.grid(row=0,column=0,sticky="nsew")
MarcoGraficaDHT.columnconfigure(0,weight=2)
MarcoGraficaDHT.columnconfigure(1,weight=1)
MarcoGraficaDHT.rowconfigure(0,weight=1)

# Marco de la grafica de radar
MarcoGraficaHCSR04 = ctk.CTkFrame(TabsMain.tab("Grafica HC-SR04"))
MarcoGraficaHCSR04.grid(row=0,column=0,sticky="nsew")
MarcoGraficaHCSR04.columnconfigure(0,weight=1)
MarcoGraficaHCSR04.rowconfigure(0,weight=2)
MarcoGraficaHCSR04.rowconfigure(1,weight=1)

# Marco de la grafica de radar
MarcoGraficaOrbital = ctk.CTkFrame(TabsMain.tab("Grafica Orbital"))
MarcoGraficaOrbital.grid(row=0,column=0,sticky="nsew")
MarcoGraficaOrbital.columnconfigure(0,weight=1)
MarcoGraficaOrbital.rowconfigure(0,weight=2)
MarcoGraficaOrbital.rowconfigure(1,weight=1)

# Grafica DHT
GraficaDHT = FigureCanvasTkAgg(GrafDHT,master=MarcoGraficaDHT)
GraficaDHT.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

# Grafica Radar
GraficaRadar = FigureCanvasTkAgg(GrafRadar,master=MarcoGraficaHCSR04)
GraficaRadar.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

# Grafica Orbital
GraficaOrbital = FigureCanvasTkAgg(GrafOrbital,master=MarcoGraficaOrbital)
GraficaOrbital.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

#columna con valores temperatura Media:
frameDer_temp = ctk.CTkFrame(MarcoGraficaDHT)
frameDer_temp.grid(row=0, column=1, padx=5, pady=5, sticky="nsew")
frameDer_temp.rowconfigure(0, weight=0)
frameDer_temp.columnconfigure(0, weight=1)

titulotemp = ctk.CTkLabel(frameDer_temp, text="Configuración Media de Temp", font=("Roboto", 15))
titulotemp.pack(pady=(10, 15))

lblMetodoCalc = ctk.CTkLabel(frameDer_temp, text="Método de cálculo:", font=("Roboto", 14))
lblMetodoCalc.pack(pady=5)

boton_Python = ctk.CTkButton(frameDer_temp, text="Calcular en Python", command=SeleccionarPython, font=("Roboto", 16), fg_color="#2980B9", height=45)
boton_Python.pack(fill="x", padx=20, pady=8)

boton_Satelite = ctk.CTkButton(frameDer_temp, text="Calcular en Satélite", command=SeleccionarSatelite, font=("Roboto", 16), fg_color="#8E44AD", height=45)
boton_Satelite.pack(fill="x", padx=20, pady=8)

lblLimiteTexto = ctk.CTkLabel(frameDer_temp, text="Límite Temp Media:", font=("Roboto", 14))
lblLimiteTexto.pack(pady=(20, 5))

entryLimiteTemp = ctk.CTkEntry(frameDer_temp, font=("Roboto", 14))
entryLimiteTemp.insert(0, str(limiteTempMedia))
entryLimiteTemp.pack(fill="x", padx=20, pady=5)

# Vincular el evento de escritura o presionar Enter para actualizar el valor automáticamente
entryLimiteTemp.bind("<KeyRelease>", actualizarLimite)

lblMediaTiempoReal = ctk.CTkLabel(frameDer_temp, text="Temp. Media Actual: Esperando datos...", font=("Roboto", 14))
lblMediaTiempoReal.pack(pady=5)

#Marco superior de los botones
frame_botones = ctk.CTkFrame(TabsMain.tab("Grafica DHT"))
frame_botones.grid(row=1,column=0, columnspan=2, padx=20,pady=10,sticky="nsew")
frame_botones.rowconfigure(0,weight=0)
frame_botones.rowconfigure(1,weight=1)
frame_botones.columnconfigure(0,weight=2)
frame_botones.columnconfigure(1,weight=2)
frame_botones.columnconfigure(2,weight=1)
titulobotones = ctk.CTkLabel(frame_botones,text="Controles sensor DHT",font=("Roboto",15),anchor="w")
titulobotones.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

#Botones Marco Superior
IniBotonDHT = ctk.CTkButton(frame_botones,text="▶️",command=DHTStart, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonDHT.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonDHT = ctk.CTkButton(frame_botones,text="⏸️",command=DHTStop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonDHT.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")
BotonConfiDHT = ctk.CTkButton(frame_botones,text="⚙️",command=DHTConfig, font=("Roboto",50),text_color="black",)
BotonConfiDHT.grid(row=1,column=2,padx=5,pady=5,sticky="nsew")
#Marco inferior de los botones
frameInf_botones = ctk.CTkFrame(window)
frameInf_botones.grid(row=3,column=0,padx=20,pady=10,sticky="nsew")
frameInf_botones.rowconfigure(0,weight=0)
frameInf_botones.columnconfigure(0,weight=1)
frameInf_botones.columnconfigure(1,weight=1)

#Marco inferior de los botones
frame_botones2 = ctk.CTkFrame(TabsMain.tab("Grafica HC-SR04"))
frame_botones2.grid(row=1,column=0, columnspan=2, padx=10,pady=10,sticky="nsew")
frame_botones2.rowconfigure(0,weight=0)
frame_botones2.rowconfigure(1,weight=1)
frame_botones2.columnconfigure(0,weight=2)
frame_botones2.columnconfigure(1,weight=2)
frame_botones2.columnconfigure(2,weight=1)
titulobotones2 = ctk.CTkLabel(frame_botones2,text="Controles sensor HCSR04",font=("Roboto",15),anchor="w")
titulobotones2.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

#Botones Marco Superior
IniBotonHCSR04 = ctk.CTkButton(frame_botones2,text="▶️",command=HCSR04Start, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonHCSR04.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonHCSR04 = ctk.CTkButton(frame_botones2,text="⏸️",command=HCSR04Stop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonHCSR04.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")
BotonConfiHCSR04 = ctk.CTkButton(frame_botones2,text="⚙️",command=DHTConfig, font=("Roboto",50),text_color="black",)
BotonConfiHCSR04.grid(row=1,column=2,padx=5,pady=5,sticky="nsew")

#Marco orbita de los botones
frame_botones3 = ctk.CTkFrame(TabsMain.tab("Grafica Orbital"))
frame_botones3.grid(row=1,column=0, columnspan=2, padx=10,pady=10,sticky="nsew")
frame_botones3.rowconfigure(0,weight=0)
frame_botones3.rowconfigure(1,weight=1)
frame_botones3.columnconfigure(0,weight=2)
frame_botones3.columnconfigure(1,weight=2)
titulobotones3 = ctk.CTkLabel(frame_botones3,text="Controles Orbita",font=("Roboto",15),anchor="w")
titulobotones3.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

IniBotonOrbita = ctk.CTkButton(frame_botones3,text="▶️",command=OrbitaStart, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonOrbita.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonOrbita = ctk.CTkButton(frame_botones3,text="⏸️",command=OrbitaStop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonOrbita.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")

#Marco inferior de los botones
frameInf_botones = ctk.CTkFrame(window,height=20)
frameInf_botones.grid(row=3,column=0,padx=5,pady=5,sticky="nsew")
frameInf_botones.rowconfigure(0,weight=1)
frameInf_botones.columnconfigure(0,weight=1)
frameInf_botones.columnconfigure(1,weight=1)
frameInf_botones.columnconfigure(2,weight=0)

#Botones marco inferior
AbrirSerialBoton = ctk.CTkButton(frameInf_botones,text="Abrir Puerto serie",command=AbrirSerial, font=("Roboto",18))
AbrirSerialBoton.grid(row=0,column=0,padx=5,pady=1,sticky="nsew")
CerrarSerialBoton = ctk.CTkButton(frameInf_botones,text="Cerrar Puerto serie",command=CerrarSerial, font=("Roboto",18))
CerrarSerialBoton.grid(row=0,column=1,padx=5,pady=1,sticky="nsew")
CambiarPuertoSerieBoton = ctk.CTkButton(frameInf_botones,text="⚙️",command=CambiarPuertoSerie, font=("Roboto",30))
CambiarPuertoSerieBoton.grid(row=0,column=2,padx=5,pady=1,sticky="nsew")

MarcoControlEventos = ctk.CTkFrame(TabsMain.tab("Registro de Eventos"))
MarcoControlEventos.grid(row=0,column=0,padx=10,pady=10,sticky="nsew")

ctk.CTkLabel(MarcoControlEventos,text="Añadir observación",font=("Roboto",16,"bold")).pack(pady=(15,5),padx=15,anchor="w")
entryObservacion = ctk.CTkEntry(MarcoControlEventos,placeholder_text="Ej: salgo a comer",font=("Roboto",14),height=40)
entryObservacion.pack(fill="x",padx=15,pady=5)

lblEstadoObservacion = ctk.CTkLabel(MarcoControlEventos,text="",font=("Roboto",12))
lblEstadoObservacion.pack(pady=2)

def GuardarObservacionUsuario():
    texto = entryObservacion.get().strip()
    if not texto:
        messagebox.showwarning("Atencion","El campo esta vacío")
        lblEstadoObservacion.configure(text="El Campo está vacío",text_color="#E74C3C")
        return
    exito = RegistrarEvento("Observación",texto)
    if exito:
        messagebox.showinfo("Éxito","Mensaje registrado correctamente")
        lblEstadoObservacion.configure("Mensaje registrado correctamente",text_color="#2ECC71")
        entryObservacion.delete(0,"end")
    else:
        messagebox.showerror("Error","No se pudo registrar el mensaje")
        lblEstadoObservacion.configure(text="Error al registrar mensaje",text_color="#E74C3C")

ctk.CTkButton(MarcoControlEventos,text="Registrar observación",command=GuardarObservacionUsuario,font=("Roboto",14),fg_color="#2ECC71",hover_color="#27AE60").pack(fill="x",padx=15,pady=5)

ctk.CTkButton(MarcoControlEventos,text="Limpiar / Nuevo registro",command=LimpiarFicheroEventos,font=("Roboto",14),fg_color="#C0392B",hover_color="#962D22").pack(fill="x",padx=15,pady=(0,10))

ctk.CTkLabel(MarcoControlEventos,text="Filtrar eventos",font=("Roboto",16,"bold")).pack(pady=(15,5),padx=15,anchor="w")

cambioFiltroTipo = ctk.CTkOptionMenu(MarcoControlEventos,values=["Todos","Comandos","Alarmas","Observación"],command = lambda e:ActualizarVisorEventos())
cambioFiltroTipo.set("Todos")
cambioFiltroTipo.pack(fill="x",padx=15,pady=5)

entryBusqueda = ctk.CTkEntry(MarcoControlEventos,placeholder_text="Filtrar por texto o fecha",font=("Roboto",14))
entryBusqueda.pack(fill="x",padx=15,pady=5)
entryBusqueda.bind("<KeyRelease>",lambda e: ActualizarVisorEventos())

MarcoVisorEventos = ctk.CTkFrame(TabsMain.tab("Registro de Eventos"))
MarcoVisorEventos.grid(row=0,column=1,padx=10,pady=10,sticky="nsew")
MarcoVisorEventos.rowconfigure(0,weight=1)
MarcoVisorEventos.rowconfigure(1,weight=1)
MarcoVisorEventos.columnconfigure(0,weight=1)

ctk.CTkLabel(MarcoVisorEventos,text="Historial de Eventos del sistema",font=("Roboto",16,"bold")).grid(row=0,column=0,padx=15,pady=(0,15),sticky="nsew")

visorTexto = ctk.CTkTextbox(MarcoVisorEventos,font=("Courier",12),state="disabled")
visorTexto.grid(row=1,column=0,padx=15,pady=15,sticky="w")

def ActualizarVisorEventos():
    tipo_sel = cambioFiltroTipo.get()
    texto_sel = entryBusqueda.get().strip()
    lista = CargarEventos(filtro_tipo=tipo_sel,filtro_texto=texto_sel)

    visorTexto.configure(state="normal")
    visorTexto.delete("0.0","end")
    if lista:
        visorTexto.insert("0.0","\n".join(lista))
    else:
        visorTexto.insert("0.0","No hay eventos registrados con los filtros seleccionados.")
    visorTexto.configure(state="disabled")
ActualizarVisorEventos()

def on_closing():
    CerrarSerial()
    window.destroy()
window.protocol("WM_DELETE_WINDOW", on_closing)

window.after(25,RefreshGUI) #llama a la funcion que hace que el grafico y las alarmas tengan la nueva informacion
window.mainloop()

```
</details>


## Version 4
Implementación del ground track para un mejor seguimiento de la misión y un sistema de turnos para una mejor comunicación entre los Arduinos.

<img width="400" height="400" alt="Imagen" src="v3.png" /> 

[![Video de la versión 4](https://img.youtube.com/vi/V-ZoL8rIrK8/hqdefault.jpg)](https://www.youtube.com/watch?v=V-ZoL8rIrK8)

### 4.1 El Arduino satélite

Finalmente, se ha añadido un sistema de turnos para que el satélite y el receptor se comuniquen sin problemas. Además de haber cambiado el ritmo de comuncación entre LoRas a 19200 baudens.

Las funcionalidades finales del satélite son:

<details>

-1º Leer datos de temperatura y humedad y enviarlos al receptor a 19200 baudens.

-2º Comprobar que dichas lecturas son correctas y reaccionar en su debido caso.

-3º Enviar o dejar de enviar los datos según el receptor, desde la interfaz gráfica, se lo ordene.

-4º Mostrarnos que funciona con un led a modo de heartbeat.

-5º Detectar distancias con un sensor de ultrasonidos.

-6º Simular una órbita polar que pasa por Castelldefels.

-7º Checksum para reenviar datos no enviados por el satélite

-8º Comunicación por turnos.


</details>


El código final del satélite es el siguiente:

<details>

```
#include <SoftwareSerial.h>
#include <DHT.h>

SoftwareSerial LoRa(10,11); // RX 10 TX 11

const unsigned long HANDSHAKE_TIMEOUT_MS = 2000;  // how long to wait for a PING
const unsigned long TURN_SAFETY_MS = 800;
const unsigned long RX_GAP_TIMEOUT_MS    = 500;   // gap after last byte -> line ended
const unsigned long EOT_RETRY_MS = 5000;

// DHT Vars
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

bool DHTState = false; // ID 2
unsigned long DHTInterval = 2000; // DHT poll freq ID 7
unsigned long LastDHT = 0;
// ---------------- Media Temp ----------------
bool MediaState = false; // ID 4 input
float   ultimos10Temp[10];        // ID 5 Output
uint8_t indiceTemp = 0;
uint8_t totalTemperaturas = 0;
float   limiteTempMedia = 0;      // ID 3 Input
uint8_t contadorMediasAltas = 0;
bool    alarmaMediaActiva = false;

// HCSR04 ------ Ultrasonido
#define TrigPin 6
#define EchoPin 5
bool RadarState = false;
unsigned long RadarInterval = 1750;   // radar poll freq
unsigned long LastRAD = 0;
int Angulo = 0;
int Direccion = 1;

// ---------------- Turn system ----------------
bool myTurn = false;
unsigned long lastRxMs = 0;       // millis() of the last received byte
unsigned long turnStartMs = 0;
// EoT-token recovery
bool        awaitingEoT = false;  // true while our EoT is in flight
unsigned long eotSentMs = 0;      // millis() of our last EoT transmission
uint8_t     eotResends  = 0;      // resends issued for the current token

// ---------------- Heap-free line reader for incoming data ----------------
char    rxBuf[48];               // Buffer de leer datos
uint8_t rxLen = 0;
// ---------------- Data ring buffer ----------------
const uint8_t  RING_SIZE = 16;
const uint8_t  REC_LEN   = 48;
char     ringBuf[RING_SIZE][REC_LEN];       // RING_SIZE*REC_LEN bytes -> 16*48=768 Bytes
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
// ---------------- Checksum ----------------
uint8_t calculateChecksum(const char *s) {
  uint8_t sum = 0;
  for (uint8_t i = 0; s[i] != '\0'; i++) {
    sum += (uint8_t)s[i];
  }
  return sum;
}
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

// ---------------- DHT Functions ----------------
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

// ---------------- Ultrasonic radar ----------------
bool EnviarRAD(int angulo) {
  digitalWrite(TrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(TrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(TrigPin, LOW);

  long echo = pulseIn(EchoPin, HIGH, 30000UL);   // 30 ms timeout (~5 m).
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

void DataCollection() {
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

void GCMDControl(char *line) {
  if (strcmp(line, "0:EoT") == 0) {
    myTurn       = true;
    turnStartMs  = millis();      // safety timeout clock starts now
    awaitingEoT  = false;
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
    limiteTempMedia = atol(line + 2)/10.0;
    contadorMediasAltas = 0;        // fresh counter for the new threshold
    Serial.print(F("Temp average limit set to "));
    Serial.println(limiteTempMedia);
  } else if (strncmp(line, "7:", 2) == 0) {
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
        GCMDControl(rxBuf);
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
  DataCollection();                 // ALWAYS queue - turn or no turn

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

```
</details>

### 4.2 El Arduino receptor

El código final del receptor es el siguiente:

<details>

```
#include <SoftwareSerial.h>

SoftwareSerial LoRa(10,11);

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
uint8_t     eotResends  = 0;      // resends issued for the current token


// Gui CMD Buffer
const uint8_t MAX_CMD = 10;
uint8_t ids[MAX_CMD];
uint16_t payloads[MAX_CMD];
uint8_t count = 0;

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

```
</details>

### 4.3 La GUI

El código final de la GUI es el siguiente:

<details>

```
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure
import customtkinter as ctk
import serial
import time
import threading
import numpy as np
from matplotlib.ticker import ScalarFormatter
from datetime import datetime
import os
from tkinter import messagebox
from PIL import Image

fichero_eventos = "registro_eventos.txt"
lockEventos = threading.Lock()
eventosDirty = False
ultimosAvisos = {}
heartbeatPerdido = False
TIMEOUT_HB = 5.0
limiteRegistrado = 30.0

# Variables globales
puntosMax = 150
datosTemp = []
datosHum = []
datosRadar=[]
historialRadar = []
datosOrbita = []
puntosOrb = 50
DHTStatus = False
HCSR04Status = False
ErrorSensorDHT = False
GrafDHTDirty = True
GrafRADARDirty = True
GrafOrbitalDirty = True
orbitaNew = False
ser = None
serOpen = False
port = "/dev/ttyACM1"
#Orbitas
mu = 398600.4418 # en km^3/s^2
RT = 6371.0 # en km
a = 6790.0 # semieje mayor
e = 0.0 # Eccentricidad
INC = np.radians(97)
RA = np.radians(30)
ARG = np.radians(10)
W_TIERRA = 7.2921159e-5      # rotación de la Tierra (rad/s)
# Customización
# Diccionario de colores customizables
ColoresConfigurables = {
    "graficaBordes":"#FFFFFF",
    "graficaFondo":"#57636E",
    "colorLTemp": "#C72020",
    "colorLHum": "#2C2CAD",
    "colorLMedia": "#E67E22",
    "colorDHTBoton": "#64BF64",
    "colorUSOBoton": "#55E9E7",
    "colorRadar": "#56EC49"
}
# Diccionario con los titulos de los botones de cambio de color
BotonesModularesColor = {
    "graficaBordes":"Color de los bordes de la grafica",
    "graficaFondo":"Color del fondo de la grafica",
    "colorLTemp": "Color de la linea de temepratura",
    "colorLHum": "Color de la linea de humedad",
    "colorLMedia": "Color de la linea de media temp.",
    "colorDHTBoton": "Color del boton DHT",
    "colorUSOBoton": "Color del boton Ultrasonido",
    "colorRadar": "Color del radar"
}
CustomColoresOriginal = ColoresConfigurables.copy() # Si no se usa el copy el python diria que simplemente son la misma direccion de memoria y no nos quedariamos con los colores originales
ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")

#Contadores
ultimoHB = 0

# Diccionario de indicadores y alarmas
Indicadores = {}

#media temperatura
datosMediaTemp = []

calcular = "python"
limiteTempMedia = 30.0
alarmaLimiteMediaTemp = False
contadorMediasAltas = 0

#para descargar archivo en excel, se necesita: pip install openpyxl
#en caso de que no lo tengamos, para que pueda funcionar el resto de cosas:
try:
    import openpyxl
    from openpyxl.styles import Font, PatternFill, Alignment
    OPENPYXL_DISPONIBLE = True
except ImportError:
    OPENPYXL_DISPONIBLE = False

#Gestión del puerto serie
def AbrirSerial():
    global ser, serOpen
    if serOpen:
        return
    try:
        ser = serial.Serial(port,baudrate=115200,timeout=1)
        serOpen = True
        messagebox.showinfo("Puerto serie",f"Puerto {port} abierto")
        RegistrarEvento("Sistema", f"Puerto {port} abierto")

    except:
        print("No se ha podido abrir el puerto serie")
        serOpen = False
        RegistrarEvento("Sistema", f"Error al abrir {port}")

def CerrarSerial():
    global ser, serOpen, ultimoHB, heartbeatPerdido
    if serOpen:
        serOpen = False
        ser.close()
        ultimoHB = 0
        heartbeatPerdido = False
        RegistrarEvento("Sistema", f"Puerto {port} cerrado")
        messagebox.showinfo("Puerto serie",f"Puerto {port} cerrado")

def CambiarPuertoSerie():
    global port
    Dialogo = ctk.CTkInputDialog(text="Introduzca el puerto serie",title="Cambio puerto serie")
    nuevo = Dialogo.get_input()
    if not nuevo:
        return
    CerrarSerial()
    port = nuevo
    AbrirSerial()
   

#Grafica TH
GrafDHT = Figure(figsize=(5,4),dpi=100)
ax = GrafDHT.add_subplot(111)
GrafDHT.patch.set_facecolor("#242526")

# Grafica RADAR
GrafRadar = Figure(figsize=(5,4),dpi=130,layout="constrained")
ax_radar = GrafRadar.add_subplot(111, projection='polar')
GrafRadar.patch.set_facecolor("#242526")

# Grafica Orbita
GrafOrbital = Figure(figsize=(6,6),dpi=100)
ax_Orb = GrafOrbital.add_subplot(111,projection="3d",computed_zorder=False)
GrafOrbital.patch.set_facecolor("#242526")
ax_Orb.patch.set_facecolor("#242526")
#poner la imagen de la tierra
RUTA_TIERRA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "tierra.jpg")
RES_LON = 250
RES_LAT = 150

try:
    imgTierra = Image.open(RUTA_TIERRA).convert("RGB").resize((RES_LON, RES_LAT), Image.LANCZOS)
    coloresTierra = np.asarray(imgTierra) / 255.0
    coloresTierra = np.transpose(coloresTierra, (1, 0, 2))
    TexturaTierraOK = True
except:
    print(f"No se ha podido cargar {RUTA_TIERRA}")
    TexturaTierraOK = False

u = np.linspace(-np.pi,np.pi,RES_LON)
v = np.linspace(0,np.pi,RES_LAT)
XT = np.outer(np.cos(u),np.sin(v))
YT = np.outer(np.sin(u), np.sin(v))
ZT = np.outer(np.ones(np.size(u)),np.cos(v))
if TexturaTierraOK:
    ax_Orb.plot_surface(XT,YT,ZT,facecolors=coloresTierra,rstride=1,cstride=1,shade=False,antialiased=False,linewidth=0,zorder=1)
else:
    ax_Orb.plot_surface(XT,YT,ZT,facecolor="#57636E",edgecolor="none",alpha=0.6,zorder=1)

E = np.linspace(0,2*np.pi,500,endpoint=False)
r_ano = a * (1 - e * np.cos(E))
nu = np.arctan2(np.sqrt(1-e**2)*np.sin(E), np.cos(E)-e)
xo = r_ano * np.cos(nu)
yo = r_ano * np.sin(nu)

x1 = xo * np.cos(ARG) - yo * np.sin(ARG)
y1 = xo * np.sin(ARG) + yo * np.cos(ARG)
y2 = y1 * np.cos(INC)
z2 = y1 * np.sin(INC)
X_ano = x1 * np.cos(RA) - y2 * np.sin(RA)
Y_ano = x1 * np.sin(RA) + y2 * np.cos(RA)
Z_ano = z2

LineaOrbFrente, = ax_Orb.plot([],[],[], color="#56EC49",linewidth=2,zorder=2)
LineaOrbAtras,  = ax_Orb.plot([],[],[], color="#56EC49",linewidth=2,zorder=0)

Marcador, = ax_Orb.plot([],[],[],'o',markersize=8,color="#E67E22",zorder=3)

ax_Orb.set_xlim(-1.35,1.35)
ax_Orb.set_ylim(-1.35,1.35)
ax_Orb.set_zlim(-1.35,1.35)
ax_Orb.set_box_aspect([1,1,1])
ax_Orb.view_init(elev=25,azim=35)
ax_Orb.set_xlabel("x RT", color="#56EC49")
ax_Orb.set_ylabel("y RT", color="#56EC49")
ax_Orb.set_zlabel("z RT", color="#56EC49")
GrafOrbital.tight_layout()
ax_Orb.tick_params(axis="both", colors= "#56EC49")

PosSat = None
VistaAnterior = None
#para evitar que la grafica de la tierra se sobreponga a la orbita dependiendo del angulo
def ActuLineasOrbita(forzar=False):
    global VistaAnterior
    vista = (ax_Orb.elev, ax_Orb.azim, getattr(ax_Orb, "roll", 0))
    if not forzar and vista == VistaAnterior:
        return
    VistaAnterior = vista
    el = np.radians(ax_Orb.elev)
    az = np.radians(ax_Orb.azim)
    d = np.array([np.cos(el)*np.cos(az), np.cos(el)*np.sin(az), np.sin(el)])
    frente = (X_ano*d[0] + Y_ano*d[1] + Z_ano*d[2]) >= 0
    xs, ys, zs = X_ano/RT, Y_ano/RT, Z_ano/RT
    LineaOrbFrente.set_data_3d(np.where(frente,xs,np.nan), np.where(frente,ys,np.nan), np.where(frente,zs,np.nan))
    LineaOrbAtras.set_data_3d(np.where(~frente,xs,np.nan), np.where(~frente,ys,np.nan), np.where(~frente,zs,np.nan))
    if PosSat is not None:
        Marcador.set_zorder(3 if np.dot(PosSat, d) >= 0 else 0)

ActuLineasOrbita(forzar=True)
#Para el mapa que muestra el satelite sobre la tierra
ROTAR_TIERRA = True
ESTACION_LAT, ESTACION_LON = 41.275518, 1.987218 #coordenadas de la estacion de tierra, en la EETAC

puntosMapa = 2000           
puntosRecientes = 60        
trazaMapa = []#(lon, lat)
tiempoSim = 0.0
posAnterior = None
estadoMapa = None           
GrafMapaDirty = False

def APuntoMapa(pos, t):
    r = np.linalg.norm(pos, axis=-1)
    lat = np.degrees(np.arcsin(np.clip(pos[...,2] / r, -1, 1)))
    giro = W_TIERRA * t if ROTAR_TIERRA else 0.0
    lon = np.degrees(np.arctan2(pos[...,1], pos[...,0]) - giro)
    return (lon + 180) % 360 - 180, lat
    
def CortarBordes(lon, lat):
    lon = np.asarray(lon, dtype=float)
    lat = np.asarray(lat, dtype=float)
    saltos = np.where(np.abs(np.diff(lon)) > 180)[0] + 1
    return np.insert(lon, saltos, np.nan), np.insert(lat, saltos, np.nan)

def RegistrarTraza(x, y, z):
    global tiempoSim, posAnterior, estadoMapa, GrafMapaDirty
    pos = np.array([x, y, z])
    r = np.linalg.norm(pos)
    if r == 0:
        return
    previa = posAnterior
    # El tiempo simulado se deduce del ángulo recorrido en la órbita
    if previa is not None:
        coseno = np.dot(pos, previa) / (r * np.linalg.norm(previa))
        tiempoSim += np.arccos(np.clip(coseno, -1, 1)) / np.sqrt(mu / r**3)
    posAnterior = pos
    lon, lat = APuntoMapa(pos, tiempoSim)
    trazaMapa.append((float(lon), float(lat)))
    if len(trazaMapa) > puntosMapa:
        trazaMapa.pop(0)
    estadoMapa = (pos, previa, tiempoSim)
    GrafMapaDirty = True

GrafMapa = Figure(figsize=(10,5), dpi=100, layout="constrained")
ax_mapa = GrafMapa.add_subplot(111)
GrafMapa.patch.set_facecolor("#242526")
ax_mapa.set_facecolor("#0B2239")
if os.path.exists(RUTA_TIERRA):
    ax_mapa.imshow(Image.open(RUTA_TIERRA).convert("RGB"), extent=[-180,180,-90,90])
ax_mapa.set_xlim(-180,180)
ax_mapa.set_ylim(-90,90)
ax_mapa.set_xticks(range(-180,181,60), [f"{abs(g)}°{'O' if g<0 else 'E' if g>0 else ''}" for g in range(-180,181,60)])
ax_mapa.set_yticks(range(-90,91,30), [f"{abs(g)}°{'S' if g<0 else 'N' if g>0 else ''}" for g in range(-90,91,30)])
ax_mapa.tick_params(colors="white", labelsize=8, length=0)
ax_mapa.grid(color="white", alpha=0.15, linewidth=0.5)

LineaAntigua, = ax_mapa.plot([], [], color="#56EC49", linewidth=1, alpha=0.45, label="Recorrido")
LineaReciente, = ax_mapa.plot([], [], color="#56EC49", linewidth=2.2, label="Últimos puntos")
LineaFutura, = ax_mapa.plot([], [], "--", color="white", linewidth=1.2, alpha=0.8, label="Próxima órbita")
MarcadorMapa, = ax_mapa.plot([], [], "o", color="#E67E22", markeredgecolor="white", markersize=9, label="Satélite")
ax_mapa.plot(ESTACION_LON, ESTACION_LAT, "^", color="#EB3D3D", markeredgecolor="white", markersize=9, linestyle="none", label="Estación")
ax_mapa.legend(loc="lower left", fontsize=8, ncols=3, facecolor="#242526", edgecolor="none", labelcolor="white")
ax_mapa.set_title("Esperando datos de órbita...", color="white", fontsize=11)

def ActuMapa():
    if estadoMapa is None:
        return
    pos, previa, t = estadoMapa
    puntos = np.array(list(trazaMapa))
    corte = max(len(puntos) - puntosRecientes, 0)
    LineaAntigua.set_data(*CortarBordes(puntos[:corte+1,0], puntos[:corte+1,1]))
    LineaReciente.set_data(*CortarBordes(puntos[corte:,0], puntos[corte:,1]))

    lon, lat = puntos[-1]
    MarcadorMapa.set_data([lon], [lat])
    r = np.linalg.norm(pos)
    u = pos / r

    # Predicción de la siguiente órbita (hacen falta dos posiciones)
    if previa is not None:
        h = np.cross(previa, pos)
        if np.linalg.norm(h) > 0:
            w = np.cross(h / np.linalg.norm(h), u)
            n = np.sqrt(mu / r**3)
            dt = np.linspace(0, 2*np.pi/n, 360)
            futuro = r * (np.cos(n*dt)[:,None]*u + np.sin(n*dt)[:,None]*w)
            LineaFutura.set_data(*CortarBordes(*APuntoMapa(futuro, t + dt)))

    ax_mapa.set_title(f"Lat {lat:.2f}°   Lon {lon:.2f}°   Alt {r - RT:.0f} km", color="white", fontsize=11)
    GraficaMapa.draw()

#Funciones SatComm
def HeartbeatIndicator():
    global ultimoHB
    ultimoHB = time.time()

def SensorDHT(Datos):
    global datosTemp,datosHum,ErrorSensorDHT, GrafDHTDirty
    if Datos == "E":
        if not ErrorSensorDHT:
            RegistrarEvento("Alarmas", "Error en el sensor DHT")
        ErrorSensorDHT=True
    elif ";" in Datos:
        TempHum = Datos.split(";")
        Temp = float(TempHum[0])
        Hum = float(TempHum[1])
        print(f"Temp: {Temp} | Hum: {Hum}") #muestra en terminal los datos
        datosTemp.append(Temp) #añade la temperatura a la lista de datos
        datosHum.append(Hum) #añade la humedad a la lista de datos
        if ErrorSensorDHT:
            RegistrarEvento("Alarmas", "Sensor DHT recuperado")
        ErrorSensorDHT = False
        GrafDHTDirty = True
    # Para tener la lista con los puntos especificados en puntosMAX
        if len(datosTemp) > puntosMax:
            datosTemp.pop(0) #elimina el dato mas antiguo
            datosHum.pop(0)
        if calcular == "python":
            CalculoDatosTemp()

#para recibir la media calculada desde el satelite
def RecibirMediaSatelite(Datos):
    global datosMediaTemp, GrafDHTDirty
    try:
        mediaSat = float(Datos)
        datosMediaTemp.append(mediaSat)
        if len(datosMediaTemp) > puntosMax:
            datosMediaTemp.pop(0)
        AlarmaMediaTemp(mediaSat)
        GrafDHTDirty = True
    except ValueError:
        pass

def RadarDatos(Datos):
    global datosRadar,GrafRADARDirty
    try:
        partes = Datos.split(";")
        angulo = float(partes[0])
        dist = float(partes[1])
        print(f"Angulo: {angulo} | Distancia {dist}")
        if dist == 0:
            dist = 0.1
        datosRadar.append((angulo, dist))
        historialRadar.append((angulo, dist))
        if len(historialRadar) > 5000:
            historialRadar.pop(0)
        GrafRADARDirty = True
        if len(datosRadar) > 3:
            datosRadar.pop(0)
    except:
        pass
def datosOrb(Datos):
    global datosOrbita, orbitaNew, GrafOrbitalDirty
    try:
        x,y,z = Datos.split(";")
        x = float(x); y = float(y); z = float(z)
        datosOrbita.append((x,y,z))
        RegistrarTraza(x, y, z)
        if len(datosOrbita) > puntosOrb:
            datosOrbita.pop(0)
        orbitaNew=True
        GrafOrbitalDirty = True
    except Exception as e:
        print(f"Error orbita{e}")
def calcularChecksum(frase):
    return sum(ord(c) for c in frase)%256
def LeerDatos ():
    while True:
        if not serOpen:
            time.sleep(0.1)
            continue
        try: #controlamos que se reciban bien los datos
            linea = ser.readline().decode('utf-8').strip() #leemos lo recibido
            if ":" in linea: #obtenemos los datos recibidos #comprobamos el formato
                Comms = linea.split(":",1)
                id = int(Comms[0])
                Datos = str(Comms[1])
                if id != 1 and Datos and not (id == 2 and Datos == "E"):
                    if ";" not in Datos:
                        print(f"Checksum no encontrado en mensaje id {id}")
                        continue
                    payload, _, checksum_str = linea.rpartition(";")
                    try:
                        checksum_recibido = int(checksum_str)
                    except ValueError:
                        print(f"Checksum invalido en mensaje id {id}")
                        continue
                    if calcularChecksum(payload) != checksum_recibido:
                        print(f"Checksum incorrecto en mensaje id {id}")
                        continue
                    Datos = payload.split(":",1)[1]
                if (id == 1):
                    HeartbeatIndicator()
                elif (id == 2):
                    SensorDHT(Datos)
                elif (id == 5):
                    RecibirMediaSatelite(Datos)
                elif (id == 6):
                    RadarDatos(Datos)
                elif (id == 8):
                    datosOrb(Datos)
        except Exception as e:
            if serOpen: # si se acaba de cerrar el puerto, no es un error
                print(f"Error: {e}")
                RegistrarLimitado("lectura", "Sistema", f"Error de lectura: {e}")
            time.sleep(0.1) #pausa

def AlarmaMediaTemp(media_actual): #alarma por si la media supera el limite
    global contadorMediasAltas, alarmaLimiteMediaTemp, limiteTempMedia
    if media_actual > limiteTempMedia:
        contadorMediasAltas += 1
        if contadorMediasAltas >= 3:
            if not alarmaLimiteMediaTemp:
                RegistrarEvento("Alarmas", f"Temperatura media alta: {media_actual:.2f} °C (límite {limiteTempMedia} °C)")
            alarmaLimiteMediaTemp = True
    else:
        if alarmaLimiteMediaTemp:
            RegistrarEvento("Alarmas", f"Temperatura media normalizada: {media_actual:.2f} °C")
        contadorMediasAltas = 0
        alarmaLimiteMediaTemp = False
def CalculoDatosTemp(): #calcula la media de los 10 ultimos datos de temperatura recibidos
    global calcular
    if calcular == "python":
        if len(datosTemp) >= 10:
            ultimos_10 = datosTemp[-10:]
            media_calc = sum(ultimos_10) / 10
            datosMediaTemp.append(media_calc)
            if len(datosMediaTemp) > puntosMax:
                datosMediaTemp.pop(0)
            AlarmaMediaTemp(media_calc)
    elif calcular == "satelite":
        pass

def cambiarLimiteTemp(choice): #cambiar el valor del limite de la temperatura media
    global limiteTempMedia
    limiteTempMedia = float(choice)

#Funcion que actualiza los datos de la grafica
def ActuGraf():
    global datosHum,datosTemp
    ax.clear() #limpia el grafico
    ax.set_facecolor(ColoresConfigurables["graficaFondo"])
    ax.plot(range(len(datosTemp)),datosTemp,color=ColoresConfigurables["colorLTemp"],label="Temperatura") #dibuja Temperatura
    ax.plot(range(len(datosHum)),datosHum,color=ColoresConfigurables["colorLHum"],label="Humedad") #dibuja Humedad
    #linea temperatura media en la grafica
    if len(datosMediaTemp) > 0:
        ax.plot(range(len(datosMediaTemp)), datosMediaTemp, color=ColoresConfigurables["colorLMedia"], label="Media Temp (10)")

    ax.legend()
    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax.set_title("Datos Temperatura y humedad",color=ColorBorde)
    ax.set_ylabel("Temperatura y humedad",color=ColorBorde)
    ax.set_xlabel("Tiempo",color=ColorBorde)
    ax.set_xlim(0,puntosMax)
    ax.tick_params(axis='both',which='both',color=ColorBorde,labelcolor=ColorBorde)
    for spine in ax.spines.values():
        spine.set_color(ColorBorde)
    ax.tick_params(axis='x', which='both', length=0, labelbottom=False)
    ax.set_ylim(10, 90)
    GraficaDHT.draw() #actualiza la grafica

def ActuRadar():
    ax_radar.clear()
    ax_radar.set_facecolor(ColoresConfigurables["graficaFondo"])

    if len(datosRadar) > 0:
        # Convert angles to radians for polar plot
        theta = np.deg2rad([d[0] for d in datosRadar])
        r = [d[1] for d in datosRadar]
        ax_radar.plot(theta, r, color=ColoresConfigurables["colorRadar"], linewidth=2)

    ax_radar.set_rscale('log')
    ax_radar.yaxis.set_major_formatter(ScalarFormatter())

    ax_radar.set_thetalim(0, np.pi)
    ax_radar.set_xticks(np.deg2rad([30, 60, 90, 120, 150]))
    ax_radar.set_yticks([2, 10, 20, 50, 100, 200, 400])

    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax_radar.tick_params(axis='x', colors=ColoresConfigurables["colorRadar"], labelsize=9)
    ax_radar.tick_params(axis='y', colors=ColoresConfigurables["colorRadar"], labelsize=8)
    ax_radar.spines['polar'].set_color(ColoresConfigurables["colorRadar"])

    ax_radar.set_ylim(1,400)

    GrafRadar.tight_layout()

    GraficaRadar.draw()

def ActuOrbita():
    global orbitaNew, PosSat
    if not orbitaNew or len (datosOrbita) == 0:
        return
    if TabsMain.get() != "Grafica Orbital":
        return
    orbitaNew = False
    x,y,z = datosOrbita[-1]
    PosSat = np.array([x,y,z])
    Marcador.set_data([x / RT],[y / RT])
    Marcador.set_3d_properties([z / RT])
    #evita que 
    ActuLineasOrbita(forzar=True)
    GraficaOrbital.draw()

# Funcion que actualiza la GUI
def RefreshGUI():
    global GrafDHTDirty, GrafRADARDirty, GrafOrbitalDirty, GrafMapaDirty, eventosDirty
    ComprobarHeartbeat()
    if eventosDirty:
        eventosDirty = False
        ActualizarVisorEventos()
    if GrafDHTDirty:
        try:
            ActuGraf() # Funcion que actualiza la grafica
            GrafDHTDirty = False
        except:
            print("Error Actu Graf DHT")
    if GrafRADARDirty:
        try:
            ActuRadar()
            GrafRADARDirty = False
        except:
            print("Error RADAR")
    if GrafOrbitalDirty:
        try:
            ActuOrbita()
            GrafOrbitalDirty = False
        except:
            print("Error orbita")
    if GrafMapaDirty and TabsMain.get() == "Mapa de la orbita":
        GrafMapaDirty = False
        try:
            ActuMapa()
        except:
            print(f"Error al crear mapa")
    # Configuracion cuadrados de las alarmas
    # El cuadrado se ha guardado como un objeto, para cambiar su informacion hay que usar la funcion de ".configure", en este caso cambia el color.
    # Los primeros if buscan si el sensor/heartbeat que queremos cambiar esta en el diccionario donde hemos guardado las referencias a los cuadrados.
    colorHB = "grey"
    colorDHT = "grey"
    colorAlarmaMediaTemp = "grey"
    if("Heartbeat" in Indicadores) and ((time.time() - ultimoHB) < 1.0):
            colorHB = "#4890D3"
    if("Sensor DHT" in Indicadores) and ErrorSensorDHT:
            colorDHT = "#EB3D3D"
    if("Alarma Media Temp" in Indicadores) and alarmaLimiteMediaTemp:
            colorAlarmaMediaTemp = "#EB3D3D"

    if len(datosMediaTemp) > 0:
        lblMediaTiempoReal.configure(text=f"Temp. Media Actual: {datosMediaTemp[-1]:.2f} °C")
    else:
        lblMediaTiempoReal.configure(text="Temp. Media Actual: Esperando datos...")

    # El .configure busca en el diccionario donde esta guardado lo que qqueremos cambiar, va a el objeto y le cambia el color.
    Indicadores["Heartbeat"].configure(fg_color=colorHB)
    Indicadores["Sensor DHT"].configure(fg_color=colorDHT)
    Indicadores["Alarma Media Temp"].configure(fg_color=colorAlarmaMediaTemp)
    IniBotonDHT.configure(fg_color=ColoresConfigurables["colorDHTBoton"])
    IniBotonHCSR04.configure(fg_color=ColoresConfigurables["colorUSOBoton"])
    PararBotonHCSR04.configure(fg_color=ColoresConfigurables["colorUSOBoton"])
    window.after(25, RefreshGUI)

# Creación de Botones de cambio de color modulares
# Funcion modular que crea los botones
def BotonModular(master,variableColor):
    def FuncionBoton():
        global ColoresConfigurables
        DialogoColor = ctk.CTkInputDialog(text="Introduzca un color en formato hexadecimal XXXXXX",title="Color nuevo")
        ColorNuevo = DialogoColor.get_input()
        if not ColorNuevo:
            return
        if ColorNuevo:
            try:
                int(ColorNuevo,16) # Comprueba que el color se pueda pasar a un entero de base 16, es decir, hexadecimal.
                if len(ColorNuevo)==6:
                    ColoresConfigurables[variableColor] = ColorNuevo
                else:
                    messagebox.showerror("Error","EL codigo hexadecimal tiene que tener 6 caracteres")
            except:
                print("Color no valido")
                messagebox.showerror("Error","Color no valido")

        if len(ColorNuevo)==6:
            ColorNuevo = f"#{ColorNuevo}"
            ColoresConfigurables[variableColor] = ColorNuevo
    BotonColor = ctk.CTkButton(master,text=BotonesModularesColor[variableColor],command=FuncionBoton,font=("Roboto",14),width=250)
    BotonColor.pack(fill='x',pady=5,padx=5)

# Funcion que hace la ventana de confi de colores
def ColorPopUp():
    ConfiColor = ctk.CTkToplevel(window)
    ConfiColor.title("Selección de colores")
    ConfiColor.geometry("500x400")
    def ColorReset():
        global ColoresConfigurables, GrafDHTDirty, GrafRADARDirty
        ColoresConfigurables = CustomColoresOriginal.copy()
        GrafDHTDirty = True
        GrafRADARDirty = True
    #Boton del Reset
    BotonReset = ctk.CTkButton(ConfiColor, text="Reset de colores",command=ColorReset,font=("Roboto",18),fg_color="#C0392B",hover_color="#962D22")
    BotonReset.pack(pady=15,padx=20,fill='x')
    #Frame Scrolleable con los botones
    ConfiColorScroll = ctk.CTkScrollableFrame(ConfiColor)
    ConfiColorScroll.pack(expand=True,fill="both",padx=20,pady=(0,20))
    BotonModular(ConfiColorScroll,"graficaBordes")
    BotonModular(ConfiColorScroll,"graficaFondo")
    BotonModular(ConfiColorScroll,"colorLTemp")
    BotonModular(ConfiColorScroll,"colorLHum")
    BotonModular(ConfiColorScroll, "colorLMedia")
    BotonModular(ConfiColorScroll,"colorDHTBoton")
    BotonModular(ConfiColorScroll,"colorUSOBoton")
    BotonModular(ConfiColorScroll,"colorRadar")

# Funciones botones principales
def DHTStart():
    global DHTStatus
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("2:1\n".encode('utf-8')) #enviamos el mensaje de iniciar
    RegistrarEvento("Comandos", "Iniciar envío del sensor DHT")
    DHTStatus = True

def DHTStop():
    global DHTStatus
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("2:0\n".encode('utf-8')) #enviamos el mensaje de iniciar
    RegistrarEvento("Comandos", "Parar envío del sensor DHT")
    DHTStatus = False

def DHTConfig():
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    DialogoIntervaloDHT = ctk.CTkInputDialog(text="Introduce intervalo de envío de 2000 a 10000 ms",title="Intervalo nuevo")
    try:
        IntervaloNuevo = int(DialogoIntervaloDHT.get_input())
    except (TypeError, ValueError):
        print("Intervalo invalido")
        return
    if 2000 <= IntervaloNuevo <= 10000:
        ser.write(f"7:{IntervaloNuevo}\n".encode('utf-8'))
        RegistrarEvento("Comandos", f"Intervalo de envío cambiado a {IntervaloNuevo} ms")
    else:
        messagebox.showerror("Error","Intervalo fuera de rango")

def HCSR04Config():
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    Dialogo = ctk.CTkInputDialog(text="Introduce intervalo del radar de 200 a 5000 ms",title="Intervalo nuevo")
    try:
        IntervaloNuevo = int(Dialogo.get_input())
    except (TypeError, ValueError):
        print("Intervalo invalido")
        return
    if 200 <= IntervaloNuevo <= 5000:
        ser.write(f"9:{IntervaloNuevo}\n".encode('utf-8'))
        RegistrarEvento("Comandos", f"Intervalo del radar cambiado a {IntervaloNuevo} ms")
    else:
        messagebox.showerror("Error","Intervalo fuera de rango")

def HCSR04Start():
    global HCSR04Status
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("6:1\n".encode('utf-8')) #enviamos el mensaje de iniciar
    RegistrarEvento("Comandos", "Iniciar sensor de distancia (radar)")
    HCSR04Status = True

def HCSR04Stop():
    global HCSR04Status
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("6:0\n".encode('utf-8')) #enviamos el mensaje de iniciar
    RegistrarEvento("Comandos", "Parar sensor de distancia (radar)")
    HCSR04Status = False

def OrbitaStart():
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("8:1\n".encode('utf-8')) #enviamos el mensaje de iniciar
    RegistrarEvento("Comandos", "Iniciar envío de la órbita")

def OrbitaStop():
    if not serOpen:
        print("Puerto serie no abierto")
        messagebox.showerror("Error","Puerto serie no abierto")
        return
    ser.write("8:0\n".encode('utf-8')) #enviamos el mensaje de iniciar
    RegistrarEvento("Comandos", "Parar envío de la órbita")

# Funcion para crear indicadores de sensores y el heartbeat de manera modular asi no hay que escribirlo muchas veces
def AgregarIndicador(nombre_texto):
    # Crear un contenedor para la fila (para que el texto y el cuadrado estén alineados)
    fila = ctk.CTkFrame(ScrollAlarmas, fg_color="transparent")
    fila.pack(side="left", padx=10, pady=5)

    # Etiqueta de texto
    lbl = ctk.CTkLabel(fila, text=nombre_texto, font=("Roboto", 13))
    lbl.pack(side="left", anchor="w")

    # Creacion del cuadrado, hay que tener en cuenta que "cuadrado" no es una variable si no una direccion de memoria
    cuadrado = ctk.CTkLabel(fila, text="", width=20, height=20, corner_radius=4, fg_color="grey")
    cuadrado.pack(side="right", padx=5)

    # Despues de crear el cuadrado, tenemos que poder cambiar el color, para eso hay que guardar donde esta el objeto en la memoria del ordenador
    # porque? Asi cuando queramos cambiar el color, solo hay que buscar donde esta guardado el objeto y al encontrarlo, usar funciones que permiten
    # cambiar
    Indicadores[nombre_texto] = cuadrado

def SeleccionarPython():
    global calcular
    calcular = "python"
    RegistrarEvento("Comandos", "Cálculo de la media en Python")
    datosMediaTemp.clear()
    if serOpen:
        ser.write("4:0\n".encode('utf-8'))

def SeleccionarSatelite():
    global calcular
    calcular = "satelite"
    RegistrarEvento("Comandos", "Cálculo de la media en el satélite")
    datosMediaTemp.clear()
    if serOpen:
        ser.write(f"3:{int(round(limiteTempMedia*10))}\n".encode('utf-8'))
        ser.write("4:1\n".encode('utf-8'))

def actualizarLimite(event=None):
    global limiteTempMedia
    try:
        limiteTempMedia = float(entryLimiteTemp.get())
        if serOpen and calcular == "satelite": #cambiar el nuevo limite de temperatura en el arduino satelite
            ser.write(f"{int(round(limiteTempMedia*10))}\n".encode('utf-8'))
    except ValueError:
        pass

def RegistrarEvento(tipo,descripcion):
    global eventosDirty
    hora = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    linea = f"[{hora}] | [{tipo.upper()}] | {descripcion}\n"
    try:
        with lockEventos:
            with open(fichero_eventos,"a",encoding="utf-8") as f:
                f.write(linea)
        eventosDirty = True # EL VISOR LO ACTUALIZA REFRESHGUI (HILO PRINCIPAL)
        return True
    except Exception as e:
        print(f"Error al guardar evento:{e}")
        return False

def RegistrarCambioLimite(event=None):
    global limiteRegistrado
    if limiteTempMedia != limiteRegistrado:
        limiteRegistrado = limiteTempMedia
        RegistrarEvento("Comandos", f"Límite de temperatura media cambiado a {limiteTempMedia} °C")

def RegistrarLimitado(clave, tipo, descripcion, intervalo=10.0):
    ultima, omitidos = ultimosAvisos.get(clave, (0, 0))
    ahora = time.time()
    if ahora - ultima < intervalo:
        ultimosAvisos[clave] = (ultima, omitidos + 1)
        return
    if omitidos:
        descripcion += f" ({omitidos} repeticiones sin apuntar)"
    ultimosAvisos[clave] = (ahora, 0)
    RegistrarEvento(tipo, descripcion)

def ComprobarHeartbeat():
    global heartbeatPerdido
    if ultimoHB == 0:
        return
    sinSenal = (time.time() - ultimoHB) > TIMEOUT_HB
    if sinSenal and not heartbeatPerdido:
        heartbeatPerdido = True
        RegistrarEvento("Alarmas", f"Heartbeat perdido (más de {TIMEOUT_HB:.0f} s sin señal)")
    elif not sinSenal and heartbeatPerdido:
        heartbeatPerdido = False
        RegistrarEvento("Alarmas", "Heartbeat recuperado")

def LimpiarFicheroEventos():
    try:
        with open(fichero_eventos,"w",encoding="utf-8") as f:
            f.write(
                f"[{datetime.now()}] | [SISTEMA] | Registro limpiado por el usuario\n"
            )
        ActualizarVisorEventos()
        lblEstadoObservacion.configure(text="Fichero limpiado con exito",text_color="#3498D8")
        messagebox.showinfo("Exito","El fichero se ha limpiado")
    except Exception as e:
        lblEstadoObservacion.configure(text="Error al limpiar el fichero.",text_color="#E74C3C")
        messagebox.showerror("Error",f"No se pudo limpiar el fichero: {e}")

def ExportarExcel():
    try:
        wb = openpyxl.Workbook()
        header_fill = PatternFill(start_color="1F4E78", end_color="1F4E78", fill_type="solid")
        header_font = Font(name="Calibri", size=11, bold=True, color="FFFFFF")

        def estilo_cabecera(ws, headers, widths):
            ws.append(headers)
            for col_idx in range(1, len(headers) + 1):
                c = ws.cell(row=1, column=col_idx)
                c.fill = header_fill
                c.font = header_font
                c.alignment = Alignment(horizontal="center", vertical="center")
            for col_idx, w in enumerate(widths, start=1):
                ws.column_dimensions[openpyxl.utils.get_column_letter(col_idx)].width = w
            ws.freeze_panes = "A2"

        # 1. Hoja de Registro de Eventos (leyendo registro_eventos.txt)
        ws_ev = wb.active
        ws_ev.title = "Registro de Eventos"
        estilo_cabecera(ws_ev, ["Fecha y Hora", "Tipo", "Descripción"], [22, 16, 55])

        eventos = CargarEventos(filtro_tipo="Todos", filtro_texto="")
        for linea in eventos:
            partes = [p.strip() for p in linea.split("|", 2)]
            if len(partes) == 3:
                fecha = partes[0].strip("[]")
                tipo = partes[1].strip("[]")
                desc = partes[2]
                ws_ev.append([fecha, tipo, desc])
            else:
                ws_ev.append(["", "", linea])
        ws_ev.auto_filter.ref = f"A1:C{max(ws_ev.max_row, 1)}"

        # 2. Hoja de Telemetría DHT
        ws_dht = wb.create_sheet(title="Telemetria DHT")
        estilo_cabecera(ws_dht, ["Muestra", "Temperatura (°C)", "Humedad (%)", "Media (ultimos 10 datos)"], [12, 18, 15, 18])
        max_len = max(len(datosTemp), len(datosHum), len(datosMediaTemp))
        for i in range(max_len):
            t = datosTemp[i] if i < len(datosTemp) else ""
            h = datosHum[i] if i < len(datosHum) else ""
            m = datosMediaTemp[i] if i < len(datosMediaTemp) else ""
            ws_dht.append([i + 1, t, h, m])

        # 3. Hoja de Radar HC-SR04
        ws_rad = wb.create_sheet(title="Radar HC-SR04")
        estilo_cabecera(ws_rad, ["Muestra", "Ángulo (°)", "Distancia (cm)"], [12, 14, 16])
        for i, (ang, dist) in enumerate(historialRadar, start=1):
            ws_rad.append([i, ang, dist])

        # 4. Hoja de Órbita
        ws_orb = wb.create_sheet(title="Orbita")
        estilo_cabecera(ws_orb, ["Muestra", "X (km)", "Y (km)", "Z (km)"], [12, 14, 14, 14])
        for i, (x, y, z) in enumerate(datosOrbita, start=1):
            ws_orb.append([i, x, y, z])

        nombre_archivo = f"sat_{datetime.now().strftime('%d-%m_%H-%M')}.xlsx"
        wb.save(nombre_archivo)
        RegistrarEvento("Sistema", f"Datos y eventos exportados a {nombre_archivo}")
        messagebox.showinfo("Éxito", f"Archivo Excel guardado como:\n{nombre_archivo}")
    except:
        messagebox.showerror("Error", f"No se pudo exportar a Excel")

def CargarEventos(filtro_tipo="Todos",filtro_texto=""):
    if not os.path.exists(fichero_eventos):
        return []
    eventos = []
    try:
        with open(fichero_eventos,"r",encoding="utf-8") as f:
            for linea in f:
                linea_limpia = linea.strip()
                if not linea_limpia:
                    continue
                if (filtro_tipo != "Todos") and f"[{filtro_tipo.upper()}]" not in linea_limpia:
                    continue
                if filtro_texto and filtro_texto.lower() not in linea_limpia.lower():
                    continue
                eventos.append(linea_limpia)
    except Exception as e:
        print(f"Error al leer eventos: {e}")
    return eventos

RegistrarEvento("Sistema", "Programa iniciado")
# Try Abrir serial
AbrirSerial()

# Inicio del hilo de leer Datos
threading.Thread(target=LeerDatos, daemon = True).start()
#El daemon=True indica que son codigos que pueden no considerarse acabados al cerrar el programa de python
# Como el hilo de LeerDatos es diferente al del hilo principal que gestiona la ventana, hay que separar funciones que actualicen el GUI de las que funcionan en el fondo para
# que no haya errores entre ellas

# GUI
window = ctk.CTk()
window.title("ControlSat")
window.geometry("1920x1080") # Tamaño de la ventana en pixeles
window.grid_rowconfigure(0,weight=0)
window.grid_rowconfigure(1,weight=1)
window.grid_rowconfigure(2,weight=4)
window.grid_rowconfigure(3,weight=1)
window.grid_columnconfigure(0,weight=1)

# Configuración parte de Arriba
# Marco Texto
MarcoArriba = ctk.CTkFrame(window, bg_color="transparent",height=50)
MarcoArriba.grid(row=0,column=0,sticky="nsew")
# Configuración del titulo
tituloLabel = ctk.CTkLabel(MarcoArriba, text="Sistema satelital",font=("Roboto",22))
tituloLabel.pack(expand=True)
# Boton colores
ColorPopUpBoton = ctk.CTkButton(MarcoArriba,text="⚙️",command=ColorPopUp,font=("Roboto",28),width=40,height=40,)
ColorPopUpBoton.place(relx=1.0,rely=0.5,anchor="e",x=-10)

#Alarmas
ScrollAlarmas = ctk.CTkScrollableFrame(window,orientation="horizontal",height=40)
ScrollAlarmas.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
# Llamar a la funcion que crea alarmas modularmente
AgregarIndicador("Heartbeat")
AgregarIndicador("Sensor DHT")
AgregarIndicador("Alarma Media Temp")

# Marco central
TabsMain = ctk.CTkTabview(window)
TabsMain.grid(row=2,column=0,padx=5,pady=5,sticky="nsew")
# Confi de las tabs
TabsMain.add("Grafica DHT")
TabsMain.add("Grafica HC-SR04")
TabsMain.add("Grafica Orbital")
TabsMain.add("Mapa de la orbita")
TabsMain.add("Registro de Eventos")
TabsMain.set("Grafica DHT")

TabsMain.tab("Grafica DHT").columnconfigure(0,weight=1)
TabsMain.tab("Grafica DHT").rowconfigure(0,weight=2)
TabsMain.tab("Grafica DHT").rowconfigure(1,weight=1)

TabsMain.tab("Grafica HC-SR04").columnconfigure(0,weight=1)
TabsMain.tab("Grafica HC-SR04").rowconfigure(0,weight=2)
TabsMain.tab("Grafica HC-SR04").rowconfigure(1,weight=1)

TabsMain.tab("Grafica Orbital").columnconfigure(0,weight=1)
TabsMain.tab("Grafica Orbital").rowconfigure(0,weight=2)
TabsMain.tab("Grafica Orbital").rowconfigure(1,weight=1)

TabsMain.tab("Registro de Eventos").columnconfigure(0,weight=1)
TabsMain.tab("Registro de Eventos").columnconfigure(1,weight=2)
TabsMain.tab("Registro de Eventos").rowconfigure(0,weight=1)

# Marco de la grafica DHT y de las medias
MarcoGraficaDHT = ctk.CTkFrame(TabsMain.tab("Grafica DHT"))
MarcoGraficaDHT.grid(row=0,column=0,sticky="nsew")
MarcoGraficaDHT.columnconfigure(0,weight=2)
MarcoGraficaDHT.columnconfigure(1,weight=1)
MarcoGraficaDHT.rowconfigure(0,weight=1)

# Marco de la grafica de radar
MarcoGraficaHCSR04 = ctk.CTkFrame(TabsMain.tab("Grafica HC-SR04"))
MarcoGraficaHCSR04.grid(row=0,column=0,sticky="nsew")
MarcoGraficaHCSR04.columnconfigure(0,weight=1)
MarcoGraficaHCSR04.rowconfigure(0,weight=2)
MarcoGraficaHCSR04.rowconfigure(1,weight=1)

# Marco de la grafica de radar
MarcoGraficaOrbital = ctk.CTkFrame(TabsMain.tab("Grafica Orbital"))
MarcoGraficaOrbital.grid(row=0,column=0,sticky="nsew")
MarcoGraficaOrbital.columnconfigure(0,weight=1)
MarcoGraficaOrbital.rowconfigure(0,weight=2)
MarcoGraficaOrbital.rowconfigure(1,weight=1)

# Grafica DHT
GraficaDHT = FigureCanvasTkAgg(GrafDHT,master=MarcoGraficaDHT)
GraficaDHT.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

# Grafica Radar
GraficaRadar = FigureCanvasTkAgg(GrafRadar,master=MarcoGraficaHCSR04)
GraficaRadar.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")

# Grafica Orbital
GraficaOrbital = FigureCanvasTkAgg(GrafOrbital,master=MarcoGraficaOrbital)
GraficaOrbital.get_tk_widget().grid(row=0,column=0,padx=5,pady=(0,5),sticky="nsew")
#actualiza punto de vista orbita

tabMapa = TabsMain.tab("Mapa de la orbita")
tabMapa.columnconfigure((0,1), weight=1)
tabMapa.rowconfigure(0, weight=1)
GraficaMapa = FigureCanvasTkAgg(GrafMapa, master=tabMapa)
GraficaMapa.get_tk_widget().grid(row=0, column=0, columnspan=2, padx=5, pady=5, sticky="nsew")
ctk.CTkButton(tabMapa, text="▶️", command=lambda: OrbitaStart(), font=("Roboto",30), fg_color="#64BF64", text_color="black").grid(row=1, column=0, padx=5, pady=5, sticky="ew")
ctk.CTkButton(tabMapa, text="⏸️", command=lambda: OrbitaStop(), font=("Roboto",30), fg_color="#64BF64", text_color="black").grid(row=1, column=1, padx=5, pady=5, sticky="ew")

def AlMoverRatonOrbita(event):
    ActuLineasOrbita()
GraficaOrbital.mpl_connect("motion_notify_event", AlMoverRatonOrbita)

#columna con valores temperatura Media:
frameDer_temp = ctk.CTkFrame(MarcoGraficaDHT)
frameDer_temp.grid(row=0, column=1, padx=5, pady=5, sticky="nsew")
frameDer_temp.rowconfigure(0, weight=0)
frameDer_temp.columnconfigure(0, weight=1)

titulotemp = ctk.CTkLabel(frameDer_temp, text="Configuración Media de Temp", font=("Roboto", 15))
titulotemp.pack(pady=(10, 15))

lblMetodoCalc = ctk.CTkLabel(frameDer_temp, text="Método de cálculo:", font=("Roboto", 14))
lblMetodoCalc.pack(pady=5)

boton_Python = ctk.CTkButton(frameDer_temp, text="Calcular en Python", command=SeleccionarPython, font=("Roboto", 16), fg_color="#2980B9", height=45)
boton_Python.pack(fill="x", padx=20, pady=8)

boton_Satelite = ctk.CTkButton(frameDer_temp, text="Calcular en Satélite", command=SeleccionarSatelite, font=("Roboto", 16), fg_color="#8E44AD", height=45)
boton_Satelite.pack(fill="x", padx=20, pady=8)

lblLimiteTexto = ctk.CTkLabel(frameDer_temp, text="Límite Temp Media:", font=("Roboto", 14))
lblLimiteTexto.pack(pady=(20, 5))

entryLimiteTemp = ctk.CTkEntry(frameDer_temp, font=("Roboto", 14))
entryLimiteTemp.insert(0, str(limiteTempMedia))
entryLimiteTemp.pack(fill="x", padx=20, pady=5)

# Vincular el evento de escritura o presionar Enter para actualizar el valor automáticamente
entryLimiteTemp.bind("<KeyRelease>", actualizarLimite)
entryLimiteTemp.bind("<Return>", RegistrarCambioLimite)
entryLimiteTemp.bind("<FocusOut>", RegistrarCambioLimite)

lblMediaTiempoReal = ctk.CTkLabel(frameDer_temp, text="Temp. Media Actual: Esperando datos...", font=("Roboto", 14))
lblMediaTiempoReal.pack(pady=5)

#Marco superior de los botones
frame_botones = ctk.CTkFrame(TabsMain.tab("Grafica DHT"))
frame_botones.grid(row=1,column=0, columnspan=2, padx=20,pady=10,sticky="nsew")
frame_botones.rowconfigure(0,weight=0)
frame_botones.rowconfigure(1,weight=1)
frame_botones.columnconfigure(0,weight=2)
frame_botones.columnconfigure(1,weight=2)
frame_botones.columnconfigure(2,weight=1)
titulobotones = ctk.CTkLabel(frame_botones,text="Controles sensor DHT",font=("Roboto",15),anchor="w")
titulobotones.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

#Botones Marco Superior
IniBotonDHT = ctk.CTkButton(frame_botones,text="▶️",command=DHTStart, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonDHT.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonDHT = ctk.CTkButton(frame_botones,text="⏸️",command=DHTStop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonDHT.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")
BotonConfiDHT = ctk.CTkButton(frame_botones,text="⚙️",command=DHTConfig, font=("Roboto",50),text_color="black",)
BotonConfiDHT.grid(row=1,column=2,padx=5,pady=5,sticky="nsew")
#Marco inferior de los botones
frameInf_botones = ctk.CTkFrame(window)
frameInf_botones.grid(row=3,column=0,padx=20,pady=10,sticky="nsew")
frameInf_botones.rowconfigure(0,weight=0)
frameInf_botones.columnconfigure(0,weight=1)
frameInf_botones.columnconfigure(1,weight=1)

#Marco inferior de los botones
frame_botones2 = ctk.CTkFrame(TabsMain.tab("Grafica HC-SR04"))
frame_botones2.grid(row=1,column=0, columnspan=2, padx=10,pady=10,sticky="nsew")
frame_botones2.rowconfigure(0,weight=0)
frame_botones2.rowconfigure(1,weight=1)
frame_botones2.columnconfigure(0,weight=2)
frame_botones2.columnconfigure(1,weight=2)
frame_botones2.columnconfigure(2,weight=1)
titulobotones2 = ctk.CTkLabel(frame_botones2,text="Controles sensor HCSR04",font=("Roboto",15),anchor="w")
titulobotones2.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

#Botones Marco Superior
IniBotonHCSR04 = ctk.CTkButton(frame_botones2,text="▶️",command=HCSR04Start, font=("Roboto",50),fg_color=ColoresConfigurables["colorUSOBoton"],text_color="black",)
IniBotonHCSR04.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonHCSR04 = ctk.CTkButton(frame_botones2,text="⏸️",command=HCSR04Stop, font=("Roboto",50),fg_color=ColoresConfigurables["colorUSOBoton"],text_color="black",)
PararBotonHCSR04.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")
BotonConfiHCSR04 = ctk.CTkButton(frame_botones2,text="⚙️",command=HCSR04Config, font=("Roboto",50),text_color="black",)
BotonConfiHCSR04.grid(row=1,column=2,padx=5,pady=5,sticky="nsew")

#Marco orbita de los botones
frame_botones3 = ctk.CTkFrame(TabsMain.tab("Grafica Orbital"))
frame_botones3.grid(row=1,column=0, columnspan=2, padx=10,pady=10,sticky="nsew")
frame_botones3.rowconfigure(0,weight=0)
frame_botones3.rowconfigure(1,weight=1)
frame_botones3.columnconfigure(0,weight=2)
frame_botones3.columnconfigure(1,weight=2)
titulobotones3 = ctk.CTkLabel(frame_botones3,text="Controles Orbita",font=("Roboto",15),anchor="w")
titulobotones3.grid(row=0,column=0,columnspan=3,sticky="ew",padx=15,pady=(8,0))

IniBotonOrbita = ctk.CTkButton(frame_botones3,text="▶️",command=OrbitaStart, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
IniBotonOrbita.grid(row=1,column=0,padx=5,pady=5,sticky="nsew")
PararBotonOrbita = ctk.CTkButton(frame_botones3,text="⏸️",command=OrbitaStop, font=("Roboto",50),fg_color=ColoresConfigurables["colorDHTBoton"],text_color="black",)
PararBotonOrbita.grid(row=1,column=1,padx=5,pady=5,sticky="nsew")

#Marco inferior de los botones
frameInf_botones = ctk.CTkFrame(window,height=20)
frameInf_botones.grid(row=3,column=0,padx=5,pady=5,sticky="nsew")
frameInf_botones.rowconfigure(0,weight=1)
frameInf_botones.columnconfigure(0,weight=1)
frameInf_botones.columnconfigure(1,weight=1)
frameInf_botones.columnconfigure(2,weight=0)

#Botones marco inferior
AbrirSerialBoton = ctk.CTkButton(frameInf_botones,text="Abrir Puerto serie",command=AbrirSerial, font=("Roboto",18))
AbrirSerialBoton.grid(row=0,column=0,padx=5,pady=1,sticky="nsew")
CerrarSerialBoton = ctk.CTkButton(frameInf_botones,text="Cerrar Puerto serie",command=CerrarSerial, font=("Roboto",18))
CerrarSerialBoton.grid(row=0,column=1,padx=5,pady=1,sticky="nsew")
CambiarPuertoSerieBoton = ctk.CTkButton(frameInf_botones,text="⚙️",command=CambiarPuertoSerie, font=("Roboto",30))
CambiarPuertoSerieBoton.grid(row=0,column=2,padx=5,pady=1,sticky="nsew")

MarcoControlEventos = ctk.CTkFrame(TabsMain.tab("Registro de Eventos"))
MarcoControlEventos.grid(row=0,column=0,padx=10,pady=10,sticky="nsew")

ctk.CTkLabel(MarcoControlEventos,text="Añadir observación",font=("Roboto",16,"bold")).pack(pady=(15,5),padx=15,anchor="w")
entryObservacion = ctk.CTkEntry(MarcoControlEventos,placeholder_text="Ej: salgo a comer",font=("Roboto",14),height=40)
entryObservacion.pack(fill="x",padx=15,pady=5)

lblEstadoObservacion = ctk.CTkLabel(MarcoControlEventos,text="",font=("Roboto",12))
lblEstadoObservacion.pack(pady=2)

def GuardarObservacionUsuario():
    texto = entryObservacion.get().strip()
    if not texto:
        messagebox.showwarning("Atencion","El campo esta vacío")
        lblEstadoObservacion.configure(text="El Campo está vacío",text_color="#E74C3C")
        return
    exito = RegistrarEvento("Observación",texto)
    if exito:
        messagebox.showinfo("Éxito","Mensaje registrado correctamente")
        lblEstadoObservacion.configure(text = "Mensaje registrado correctamente",text_color="#2ECC71")
        entryObservacion.delete(0,"end")
    else:
        messagebox.showerror("Error","No se pudo registrar el mensaje")
        lblEstadoObservacion.configure(text="Error al registrar mensaje",text_color="#E74C3C")

ctk.CTkButton(MarcoControlEventos,text="Registrar observación",command=GuardarObservacionUsuario,font=("Roboto",14),fg_color="#2ECC71",hover_color="#27AE60").pack(fill="x",padx=15,pady=5)
ctk.CTkButton(MarcoControlEventos,text="Limpiar / Nuevo registro",command=LimpiarFicheroEventos,font=("Roboto",14),fg_color="#C0392B",hover_color="#962D22").pack(fill="x",padx=15,pady=(0,10))
ctk.CTkButton(MarcoControlEventos, text="Exportar a Excel (.xlsx)",command=ExportarExcel,font=("Roboto", 14),fg_color="#1F4E78",hover_color="#163A5C").pack(fill="x", padx=15, pady=(0, 10))
ctk.CTkLabel(MarcoControlEventos,text="Filtrar eventos",font=("Roboto",16,"bold")).pack(pady=(15,5),padx=15,anchor="w")

cambioFiltroTipo = ctk.CTkOptionMenu(MarcoControlEventos,values=["Todos","Comandos","Alarmas","Sistema","Observación"],command = lambda e:ActualizarVisorEventos())
cambioFiltroTipo.set("Todos")
cambioFiltroTipo.pack(fill="x",padx=15,pady=5)

entryBusqueda = ctk.CTkEntry(MarcoControlEventos,placeholder_text="Filtrar por texto o fecha",font=("Roboto",14))
entryBusqueda.pack(fill="x",padx=15,pady=5)
entryBusqueda.bind("<KeyRelease>",lambda e: ActualizarVisorEventos())

MarcoVisorEventos = ctk.CTkFrame(TabsMain.tab("Registro de Eventos"))
MarcoVisorEventos.grid(row=0,column=1,padx=10,pady=10,sticky="nsew")
MarcoVisorEventos.rowconfigure(0,weight=0)
MarcoVisorEventos.rowconfigure(1,weight=1)
MarcoVisorEventos.columnconfigure(0,weight=1)

ctk.CTkLabel(MarcoVisorEventos,text="Historial de Eventos del sistema",font=("Roboto",16,"bold")).grid(row=0,column=0,padx=15,pady=(0,15),sticky="nsew")

visorTexto = ctk.CTkTextbox(MarcoVisorEventos,font=("Courier",12),state="disabled")
visorTexto.grid(row=1,column=0,padx=15,pady=(5,15),sticky="nsew")

def ActualizarVisorEventos():
    tipo_sel = cambioFiltroTipo.get()
    texto_sel = entryBusqueda.get().strip()
    lista = CargarEventos(filtro_tipo=tipo_sel,filtro_texto=texto_sel)

    visorTexto.configure(state="normal")
    visorTexto.delete("0.0","end")
    if lista:
        visorTexto.insert("0.0","\n".join(lista))
    else:
        visorTexto.insert("0.0","No hay eventos registrados con los filtros seleccionados.")
    visorTexto.configure(state="disabled")
ActualizarVisorEventos()

def on_closing():
    CerrarSerial()
    RegistrarEvento("Sistema", "Programa cerrado")
    window.destroy()
window.protocol("WM_DELETE_WINDOW", on_closing)

window.after(25,RefreshGUI) #llama a la funcion que hace que el grafico y las alarmas tengan la nueva informacion
window.mainloop()

```
</details>

## Proof-of-Concept de comunicacion en binario

Aun que no se haya implementado, hay un proof of concept de la comunicación en binario con solo un sensor, el codigo ha sido mayoritariamente generado por IA e incluye una pequeña maquina de estado que se muestra en esta imagen:
<img width="400" height="400" alt="Imagen" src="ground_state_machine.png" /> 

## <ins>Disclaimer IA:</ins>

Ha habido uso de la IA para **debugging**, para consultar posibles **optimizaciones** en el codigo y para hacer algunos de los tests unitarios y los proof-of-concepts (PoC)
Se han usado modelos de pesos abiertos (Gemma 4 26B A4B QAT Q4_K_XL y Qwen 4 35B A3B Q4_K_XL) corriendo con inferencia local.
