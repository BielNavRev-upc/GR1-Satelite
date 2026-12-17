# Proyecto de CC: Satelite Grupo 1 2026/2027
Biel Navarro, Laia Almira, Nicolás Sobrino

Sistema de satelite capaz de leer datos de sensores de temperatura, humedad y ultrasonidos (radar) y enviarlos a una estacion de tierra para representarlos en una GUI con python y con la misma GUI enviar comandos de vuelta al arduino satelite.
## Version 1
Creación e inicio del proyecto.
En esta fase del proyecto conectamos dos placas de Arduino por cable en los puertos TX y RX para que el Arduino que cumple la función de satélite sea capaz de enviar datos a otro Arduino el cual funcionará como una estación de tierra y podrá, a través de una interfaz gráfica sencilla, mostrar los datos recibidos de temperatura y humedad. <img width="400" height="400" alt="Imagen" src="version1-proyecto-cc.png" />


[Video de la versión 1](https://youtu.be/V-ZoL8rIrK8)

### 1.1 El Arduino satélite
El satélite tiene conectado un sensor de temperatura y humedad, el cual hará su función en periodos de tiempo determinados desde el código de Arduino. Además, el satélite enviará o dejará de enviar los datos a partir del momento en que la estación de tierra envíe un mensaje determinado. El código del satélite durante las versión 1 es el siguiente:


### 1.2 El Arduino receptor

### 1.3 La GUI


## Version 2
Implementación de las alarmas dentro de la GUI, 
[Video de la versión 2](https://youtu.be/V-ZoL8rIrK8)

### 2.1 El Arduino satélite

### 2.2 El Arduino receptor

### 2.3 La GUI

## Version 3
Implementación del sistema de comunicaciones LoRa
[Video de la versión 3](https://youtu.be/V-ZoL8rIrK8) 

### 3.1 El Arduino satélite

### 3.2 El Arduino receptor

### 3.3 La GUI

## Version 4
Implementación de
[Video de la versión 4]() 

### 4.1 El Arduino satélite

### 4.2 El Arduino receptor

### 4.3 La GUI


## <ins>Disclaimer IA:</ins>

Ha habido uso de la IA para **debugging** y para consultar posibles **optimizaciones** en el codigo. 
Se han usado modelos de pesos abiertos (Gemma 4 26B A4B QAT Q4_K_XL y Qwen 3.6 35B A3B Q4_K_XL) corriendo con inferencia local.
