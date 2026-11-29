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
datosOrbita = []
puntosOrb = 50
orbitaNew = False
DHTStatus = False
HCSR04Status = False
ErrorSensorDHT = False
GrafDHTViejo = True
GrafRADARViejo = True
ser = None
serOpen = False
port = "/dev/ttyACM0"
# COEs
mu = 398600.4418 # en km^3/s^2
RT = 6371.0 # en km
a = 6790.0 # semieje mayor
e = 0.0 #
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
        if ser is not None:
            try: ser.close()
            except Exception: pass
        ser = serial.Serial(port,baudrate=9600,timeout=1)
        serOpen = True
        ser.write(f"3:{limiteTempMedia}\n".encode('utf-8'))
    except Exception:
        print("No se ha podido abrir el puerto serie")
        ser = None
        serOpen = False

def CerrarSerial():
    global ser, serOpen
    serOpen = False
    if ser is not None:
        try: ser.close()
        except Exception: pass
    ser = None

def CambiarPuertoSerie():
    global ser, serOpen, port
    Dialogo = ctk.CTkInputDialog(text="Introduzca el puerto serie",title="Cambio puerto serie")
    port = Dialogo.get_input()
    if not port: return
    try:
        handleNuevo = serial.Serial(port,baudrate=9600,timeout=1)
        viejo = ser
        ser = handleNuevo
        serOpen = True
        if viejo is not None:
            try: viejo.close()
            except Exception: pass
        ser.write(f"3:{limiteTempMedia}\n".encode('utf-8'))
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
ax_Orb.set_facecolor("#242526")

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
    global datosTemp,datosHum,ErrorSensorDHT,GrafDHTViejo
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
        GrafDHTViejo = True
    # Para tener la lista con los puntos especificados en puntosMAX
    if len(datosTemp) > puntosMax:
        datosTemp.pop(0) #elimina el dato mas antiguo
        datosHum.pop(0) 
    if calcular == "python":
            CalculoDatosTemp()
        
#para recibir la media calculada desde el satelite
def RecibirMediaSatelite(Datos):
    global datosMediaTemp, GrafDHTViejo
    try:
        mediaSat = float(Datos)
        datosMediaTemp.append(mediaSat)
        if len(datosMediaTemp) > puntosMax:
            datosMediaTemp.pop(0)
        AlarmaMediaTemp(mediaSat)
        GrafDHTViejo = True
    except ValueError:
        pass

def RadarDatos(Datos):
    global datosRadar, GrafRADARViejo
    try:
        partes = Datos.split(";")
        angulo = float(partes[0])
        dist = float(partes[1])
        if dist == 0:
            dist = 0.1
        datosRadar.append((angulo, dist))
        GrafRADARViejo = True
        if len(datosRadar) > 3:
            datosRadar.pop(0)
    except:
        pass

def LeerDatos ():
    global ErrorSensorDHT
    while True:
        handle = ser
        if serOpen and handle is not None:
            try: #controlamos que se reciban bien los datos
                linea = handle.readline().decode('utf-8').strip() #leemos lo recibido
            except Exception:
                time.sleep(0.1)
                continue
            if linea:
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
                elif (id == 8):
                    dataOrb(Datos)
            else:
                time.sleep(0.1)
            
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

def dataOrb(Datos):
    global datosOrbita, orbitaNew
    try:
        t,x,y,z,r = Datos.split(";")
        t = float(t); x = float(x); y = float(y); z = float(z)
        r = float(r)
        datosOrbita.append((t,x,y,z,r))
        if len(datosOrbita) > puntosOrb:
            datosOrbita.pop(0)
        orbitaNew=True
    except Exception as e:
        print(f"Error orbita{e}")

#Funcion que actualiza los datos de la grafica
def ActuGraf():
    if TabsMain.get() != "Grafica DHT": return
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
    if TabsMain.get() != "Grafica HC-SR04": return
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
    t,x,y,z,r = datosOrbita[-1]
    Marcador.set_data([x / RT],[y / RT])
    Marcador.set_3d_properties([z / RT])
    GraficaOrbital.draw()

# Funcion que actualiza la GUI
def RefreshGUI():
    global GrafDHTViejo, GrafRADARViejo
    try:
        if GrafDHTViejo:
            ActuGraf() # Funcion que actualiza la grafica
            GrafDHTViejo = False
    except Exception as eD:
        print(f"Error Actugraf{eD}")
    try:
        if GrafRADARViejo:
            ActuRadar()
            GrafRADARViejo = False
    except Exception as eR:
        print(f"Error RAD: {eR}")
    try:
        ActuOrbita()
    except Exception as ex:
        print(f"Error ActOrb: {ex}")
    # Configuracion cuadrados de las alarmas
    # El cuadrado se ha guardado como un objeto, para cambiar su informacion hay que usar la funcion de ".configure", en este caso cambia el color.
    # Los primeros if buscan si el sensor/heartbeat que queremos cambiar esta en el diccionario donde hemos guardado las referencias a los cuadrados.
    try:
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
    except Exception as eC:
        print(f"Error GUI Col {eC}")    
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
TabsMain.add("Grafica Orbital")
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
