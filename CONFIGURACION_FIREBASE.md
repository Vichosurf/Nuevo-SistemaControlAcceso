# Configuración Firebase — SistemaControlAcceso

Proyecto Firebase previsto: sistemacontrolacceso-ec360.
Paquete Android: com.example.sistemacontrolacceso.

## Android

1. Registra o selecciona la aplicación Android correspondiente en Firebase Console.
2. El archivo app/google-services.json ya está incluido y coincide con el proyecto sistemacontrolacceso-ec360 y el paquete com.example.sistemacontrolacceso. Si cambias el registro Android o el proyecto, descárgalo de nuevo desde Firebase Console.
3. Habilita Anonymous en Authentication para el prototipo Android/Firestore/RTDB.
4. Si vas a utilizar el inicio de sesión Google nativo, configura además el proveedor Google, los SHA-1/SHA-256 y el OAuth Client ID Web.
5. Copia firebase.properties.example como firebase.properties en la raíz y completa firebase_database_url con la URL real de Realtime Database. La URL proporcionada para este proyecto es `https://sistemacontrolacceso-ec360-default-rtdb.firebaseio.com/`.

## Firebase Realtime Database

La RTDB es el canal de comando/telemetría con el firmware nuevo:
- Android escribe /comandos/ultimo.
- WeMos lee /comandos/ultimo y confirma /acceso/secuenciaComandoConfirmada.
- WeMos publica las lecturas en /sensores y el estado en /acceso.

Crea la instancia RTDB en Firebase Console y publica firebase.database.rules.json. La regla usa el correo wemos-device@example.com como identidad del dispositivo. Si eliges otro correo, cambia también las reglas y firmware/WemosDirectFirebase/secrets.h.

## WeMos D1 directo

Para un circuito donde el WeMos lee los sensores y controla actuadores directamente, utiliza:
firmware/WemosDirectFirebase/WemosDirectFirebase.ino

1. Instala ESP8266 Core con la URL:
   http://arduino.esp8266.com/stable/package_esp8266com_index.json
2. Instala FirebaseClient de Mobizt y Servo. La biblioteca anterior Firebase-ESP-Client está obsoleta.
3. Copia secrets.example.h como secrets.h dentro de la carpeta del sketch.
4. Completa SSID y contraseña de Wi-Fi 2.4 GHz con Internet, API key, URL RTDB y usuario Email/Password del dispositivo.
5. Carga el sketch y abre el Monitor serie a 115200 baudios.

No subas secrets.h, contraseñas, tokens ni claves de servicio al repositorio.

## Red local y nube

El WeMos crea un AP de laboratorio llamado SistemaControlAcceso (contraseña inicial 12345678, IP 192.168.4.1) para controlar por HTTP aunque no haya Internet. También intenta conectarse como estación a un router 2.4 GHz. Para que Android y WeMos usen Firebase, ambos necesitan Internet; conéctalos al mismo router y utiliza en la app la IP STA que aparece en el Monitor serie. Si el teléfono se conecta directamente al AP propio del WeMos, HTTP local funciona, pero ese AP no proporciona Internet por defecto.

## Cloud Firestore

Cloud Firestore mantiene la bitácora de eventos que la aplicación guarda primero en una cola local y elimina solo tras recibir confirmación de escritura. Sus reglas permanecen en firestore.rules.

## Firmware anterior con Arduino Uno

firmware/WemosFirebase/WemosFirebase.ino es una variante distinta que utiliza el WeMos como puente Wi-Fi/Firebase hacia un Arduino Uno mediante UART. No la mezcles con el firmware directo anterior, salvo que el montaje físico realmente incluya ambas placas y el cableado UART.

## Despliegue de reglas

Desde una terminal con Firebase CLI y una cuenta autorizada:
firebase login
firebase use sistemacontrolacceso-ec360
firebase deploy --only database,firestore:rules

Comprueba el proyecto activo antes de desplegar. No se han desplegado estas reglas en Firebase Console desde este repositorio.

## Seguridad

El checksum SHA-256 es una comprobación básica y no autentica el dispositivo. La autorización RTDB depende de Firebase Authentication y las reglas. El enlace HTTP local no está cifrado y el AP de demostración debe cambiar su contraseña antes de cualquier uso distinto de pruebas académicas.
