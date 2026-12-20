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
Implementación de las alarmas dentro de la GUI,

<img width="400" height="400" alt="Imagen" src="v2.png" /> 

[![Video de la versión 2](https://img.youtube.com/vi/ery4VtAT7kw/hqdefault.jpg)](https://youtu.be/ery4VtAT7kw)

### 2.1 El Arduino satélite

El código del satélite durante las versión 2 es el siguiente:

<details>

```
```
</details>

### 2.2 El Arduino receptor

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>

### 2.3 La GUI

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
Implementación del sistema de comunicaciones LoRa

<img width="400" height="400" alt="Imagen" src="v3.png" /> 

[![Video de la versión 3](https://img.youtube.com/vi/V-ZoL8rIrK8/hqdefault.jpg)](https://www.youtube.com/watch?v=V-ZoL8rIrK8)

### 3.1 El Arduino satélite

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>

### 3.2 El Arduino receptor

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>

### 3.3 La GUI

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>


## Version 4
Implementación del ground track y sistema de turnos

<img width="400" height="400" alt="Imagen" src="v3.png" /> 

[![Video de la versión 4](https://img.youtube.com/vi/V-ZoL8rIrK8/hqdefault.jpg)](https://www.youtube.com/watch?v=V-ZoL8rIrK8)

### 4.1 El Arduino satélite

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>

### 4.2 El Arduino receptor

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>

### 4.3 La GUI

El código del receptor durante las versión 2 es el siguiente:

<details>

```
```
</details>

## Proof-of-Concept de comunicacion en binario

Aun que no se haya implementado, hay un proof of concept de la comunicación en binario con solo un sensor, el codigo ha sido mayoritariamente generado por IA e incluye una pequeña maquina de estado que se muestra en esta imagen:
<img width="400" height="400" alt="Imagen" src="ground_state_machine.png" /> 

## <ins>Disclaimer IA:</ins>

Ha habido uso de la IA para **debugging**, para consultar posibles **optimizaciones** en el codigo y para hacer algunos de los tests unitarios y los proof-of-concepts (PoC)
Se han usado modelos de pesos abiertos (Gemma 4 26B A4B QAT Q4_K_XL y Qwen 4 35B A3B Q4_K_XL) corriendo con inferencia local.
