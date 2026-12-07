#include <SoftwareSerial.h>

// Configura los pines digitales 10 y 11
SoftwareSerial mySerial(10, 11); // RX, TX (azul, naranja)

void setup() {
   // Inicializa el puerto serie principal
   Serial.begin(19200);
   // Inicializa el puerto serie
   mySerial.begin(9600);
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
   }
}
void GroundCMDControl(){
   String GroundCMD = Serial.readStringUntil('\n');
   GroundCMD.trim();
   String ID = GroundCMD.substring(0,2);
   GroundCMD.remove(0,2);
   if (ID == "2:"){
    Serial.println("Recibo ID 2");
      if (GroundCMD == "i"){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
         mySerial.println("2:i");
      } else if (GroundCMD == "p"){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
         mySerial.println("2:p");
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
    Serial.println("Recibo ID 6");
      if (GroundCMD == "i"){ //Si recibe de la interfaz 'i' (Iniciar) o 'r' (Reanudar), envía una "i" al emisor
         mySerial.println("6:i");
      } else if (GroundCMD == "p"){ //Si recibe de la interfaz 'p' (Parar), envía una "p" al emisor
         mySerial.println("6:p");
      } else{
         mySerial.print(ID);
         mySerial.println(GroundCMD);
      }
   }
}
void SatFeedControl(String ID,String satFeed,unsigned long Now){ //Controla los datos (el feed) que llega del satelite
    if(ID == "1:"){
        Serial.println(ID);
<<<<<<< HEAD
=======
        heartbeat = true;
        digitalWrite(heartbeatLED,HIGH);
        lastHeartbeatTurnOFF = Now;
>>>>>>> origin/master
    } else {
        int puntoycoma = satFeed.lastIndexOf(';');
        if (puntoycoma != -1){
            String mensajePuro = satFeed.substring(0, puntoycoma);
            byte checksumRecibido = satFeed.substring(puntoycoma+1).toInt();
            if(calcularChecksum(mensajePuro)!=checksumRecibido){
                return;
            }
            satFeed = mensajePuro + ";" + String(checksumRecibido);
<<<<<<< HEAD
            if(ID == "2:"){
                Serial.print(ID);
                Serial.println(satFeed);//muestra los datos recibidos
            } else if(ID == "5:"){
                Serial.print(ID);
                Serial.println(satFeed);//muestra los datos recibidos
            } else if(ID == "6:"){
                Serial.print(ID);
                Serial.println(satFeed);//muestra los datos recibidos
            } else if(ID == "8:"){
                Serial.print(ID);
                Serial.println(satFeed);
            }
        }
    }
}
byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
}
=======
            if((ID == "2:") && SendTH){
                Serial.print(ID);
                Serial.println(satFeed);//muestra los datos recibidos
                lastValidTH = Now;
            } else if((ID == "5:") && SendTH){
                Serial.print(ID);
                Serial.println(satFeed);//muestra los datos recibidos
            } else if((ID == "6:") && actRadar){
                Serial.print(ID);
                Serial.println(satFeed);//muestra los datos recibidos
                lastRadar = Now;
            } else if(ID == "8:"){
                Serial.print(ID);
                Serial.println(satFeed);
                LastOrbUpdate = Now;
            }
        }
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
byte calcularChecksum(String Frase){
    unsigned int suma = 0;
    for (unsigned int i = 0; i < Frase.length();i++){
    suma += (unsigned char)Frase.charAt(i);
    }
    return (byte)(suma%256);
}
>>>>>>> origin/master
