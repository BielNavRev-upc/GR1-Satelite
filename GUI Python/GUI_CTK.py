from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure
import customtkinter as ctk
import serial
import time
import threading
import numpy as np
from matplotlib.ticker import ScalarFormatter
import matplotlib.dates as mdates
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
ventanaTiempoGraficaS = 120.0  # ventana de tiempo visible en la gráfica de temp/humedad, en segundos
datosTemp = []   # ahora guarda tuplas (marca de tiempo time.time(), valor)
datosHum = []    # ahora guarda tuplas (marca de tiempo time.time(), valor)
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
   

# --- Utilidades de tiempo para la gráfica de temperatura/humedad ---
def UltimoInstante():
    # Instante real de la última medida recibida (o el actual si todavía no hay datos)
    referencias = [lista[-1][0] for lista in (datosTemp, datosHum, datosMediaTemp) if lista]
    return max(referencias) if referencias else time.time()

def PurgarMedidasAntiguas():
    # Elimina las medidas que ya han salido de la ventana temporal de la gráfica
    limite = UltimoInstante() - ventanaTiempoGraficaS
    while datosTemp and datosTemp[0][0] < limite:
        datosTemp.pop(0)
    while datosHum and datosHum[0][0] < limite:
        datosHum.pop(0)
    while datosMediaTemp and datosMediaTemp[0][0] < limite:
        datosMediaTemp.pop(0)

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
        momentoRecepcion = time.time() #instante real en el que llega la medida
        datosTemp.append((momentoRecepcion, Temp)) #añade la temperatura con su marca de tiempo
        datosHum.append((momentoRecepcion, Hum)) #añade la humedad con su marca de tiempo
        if ErrorSensorDHT:
            RegistrarEvento("Alarmas", "Sensor DHT recuperado")
        ErrorSensorDHT = False
        GrafDHTDirty = True
        # Eliminamos las medidas que ya han salido de la ventana temporal
        PurgarMedidasAntiguas()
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
        datosMediaTemp.append((time.time(), mediaSat)) #guardamos también la hora de recepción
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
            ultimos_10 = [valor for _, valor in datosTemp[-10:]]
            media_calc = sum(ultimos_10) / 10
            # La media se guarda con la hora de la última medida usada
            datosMediaTemp.append((datosTemp[-1][0], media_calc))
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
    # Cada medida se dibuja en su hora real de recepción
    if datosTemp:
        ax.plot([datetime.fromtimestamp(t) for t, _ in datosTemp], [v for _, v in datosTemp],
                color=ColoresConfigurables["colorLTemp"],label="Temperatura") #dibuja Temperatura
    if datosHum:
        ax.plot([datetime.fromtimestamp(t) for t, _ in datosHum], [v for _, v in datosHum],
                color=ColoresConfigurables["colorLHum"],label="Humedad") #dibuja Humedad
    #linea temperatura media en la grafica
    if len(datosMediaTemp) > 0:
        ax.plot([datetime.fromtimestamp(t) for t, _ in datosMediaTemp], [v for _, v in datosMediaTemp],
                color=ColoresConfigurables["colorLMedia"], label="Media Temp (10)")

    ax.legend()
    ColorBorde = ColoresConfigurables["graficaBordes"]
    ax.set_title("Datos Temperatura y humedad",color=ColorBorde)
    ax.set_ylabel("Temperatura y humedad",color=ColorBorde)
    ax.set_xlabel("tiempo",color=ColorBorde)
    # El eje x va en hora real (HH:MM:SS) y la vista se ajusta a la ventana temporal
    ax.xaxis.set_major_locator(mdates.AutoDateLocator(minticks=3, maxticks=8))
    ax.xaxis.set_major_formatter(mdates.DateFormatter("%H:%M:%S"))
    tRef = UltimoInstante()
    ax.set_xlim(datetime.fromtimestamp(tRef - ventanaTiempoGraficaS),
                datetime.fromtimestamp(tRef + ventanaTiempoGraficaS * 0.02))
    ax.tick_params(axis='both',which='both',color=ColorBorde,labelcolor=ColorBorde)
    for spine in ax.spines.values():
        spine.set_color(ColorBorde)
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
        lblMediaTiempoReal.configure(text=f"Temp. Media Actual: {datosMediaTemp[-1][1]:.2f} °C")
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
        estilo_cabecera(ws_dht, ["Muestra", "Hora de recepción", "Temperatura (°C)", "Humedad (%)", "Media (ultimos 10 datos)"], [12, 22, 18, 15, 18])
        max_len = max(len(datosTemp), len(datosHum), len(datosMediaTemp))
        for i in range(max_len):
            t = datetime.fromtimestamp(datosTemp[i][0]).strftime("%Y-%m-%d %H:%M:%S") if i < len(datosTemp) else ""
            temp = datosTemp[i][1] if i < len(datosTemp) else ""
            h = datosHum[i][1] if i < len(datosHum) else ""
            m = datosMediaTemp[i][1] if i < len(datosMediaTemp) else ""
            ws_dht.append([i + 1, t, temp, h, m])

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
