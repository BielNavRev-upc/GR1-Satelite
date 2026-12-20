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


El código del rceptor durante las versión 1 es el siguiente:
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
Implementación de las alarmas dentro de la GUI,

<img width="400" height="400" alt="Imagen" src="v2.png" /> 

[![Video de la versión 2](https://img.youtube.com/vi/ery4VtAT7kw/hqdefault.jpg)](https://youtu.be/ery4VtAT7kw)

### 2.1 El Arduino satélite

### 2.2 El Arduino receptor

### 2.3 La GUI


## Version 3
Implementación del sistema de comunicaciones LoRa

<img width="400" height="400" alt="Imagen" src="v3.png" /> 

[![Video de la versión 3](https://img.youtube.com/vi/V-ZoL8rIrK8/hqdefault.jpg)](https://www.youtube.com/watch?v=V-ZoL8rIrK8)

### 3.1 El Arduino satélite

### 3.2 El Arduino receptor

### 3.3 La GUI


## Version 4
Implementación del ground track y sistema de turnos

<img width="400" height="400" alt="Imagen" src="v3.png" /> 

[![Video de la versión 4](https://img.youtube.com/vi/V-ZoL8rIrK8/hqdefault.jpg)](https://www.youtube.com/watch?v=V-ZoL8rIrK8)

### 4.1 El Arduino satélite

### 4.2 El Arduino receptor

### 4.3 La GUI

## Proof-of-Concept de comunicacion en binario

Aun que no se haya implementado, hay un proof of concept de la comunicación en binario con solo un sensor, el codigo ha sido mayoritariamente generado por IA e incluye una pequeña maquina de estado que se muestra en esta imagen:
<img width="400" height="400" alt="Imagen" src="ground_state_machine.png" /> 

## <ins>Disclaimer IA:</ins>

Ha habido uso de la IA para **debugging**, para consultar posibles **optimizaciones** en el codigo y para hacer algunos de los tests unitarios y los proof-of-concepts (PoC)
Se han usado modelos de pesos abiertos (Gemma 4 26B A4B QAT Q4_K_XL y Qwen 4 35B A3B Q4_K_XL) corriendo con inferencia local.
