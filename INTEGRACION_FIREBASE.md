# Integración Firebase / Android / WeMos

El repositorio contiene dos variantes de firmware. Para el montaje actual con los sensores y actuadores conectados directamente al WeMos D1, utiliza la variante nueva descrita primero.

## Variante recomendada: WeMos D1 directo

Archivo: firmware/WemosDirectFirebase/WemosDirectFirebase.ino

- El ESP8266 crea un punto de acceso para control local por HTTP.
- También se conecta a un router 2.4 GHz para acceder a Firebase Realtime Database.
- Android utiliza HTTP local como ruta directa y refleja el comando en RTDB cuando hay Internet.
- Si HTTP no está disponible, Android intenta enviar el comando por RTDB y espera la confirmación del WeMos.
- El WeMos publica telemetría en /sensores y estado/confirmación en /acceso.

No requiere Arduino Uno ni comunicación UART.

## Firebase Android

1. Package: com.example.sistemacontrolacceso.
2. El archivo app/google-services.json ya está incluido y corresponde al proyecto sistemacontrolacceso-ec360 y al paquete com.example.sistemacontrolacceso.
3. Habilitar Anonymous en Firebase Authentication para el prototipo.
4. Crear la instancia Realtime Database y configurar su URL real en firebase.properties.
5. Cloud Firestore se utiliza separadamente para la bitácora de eventos de la aplicación.

## Firebase WeMos

1. Habilitar Email/Password en Firebase Authentication.
2. Crear un usuario exclusivo del dispositivo; el correo debe coincidir con las reglas de RTDB.
3. Crear firmware/WemosDirectFirebase/secrets.h copiando secrets.example.h y completar Wi-Fi, API key, Database URL y credenciales. secrets.h no se sube a Git.
4. Instalar ESP8266 Core, FirebaseClient de Mobizt y Servo para la variante de firmware directo.
5. Publicar firebase.database.rules.json en el proyecto Firebase correcto.

## Alternativa heredada: Arduino Uno + WeMos puente UART

El archivo firmware/WemosFirebase/WemosFirebase.ino conserva la arquitectura anterior en que:
- Arduino Uno controla sensores/actuadores.
- WeMos funciona como puente a Firebase RTDB.
- Ambas placas intercambian tramas por UART (SoftwareSerial).

Solo utiliza esa variante si tu circuito físico incluye Arduino Uno y el cableado UART descrito en el propio sketch. No cargues simultáneamente ambos firmware en una misma placa.

## Datos de Firebase

Estructura RTDB prevista:
- /sensores: distancia, luz, barrera, modo, RSSI, IP y hora de actualización.
- /comandos/ultimo: seq, comando, payload, timestamp y checksum.
- /acceso: barrera, ángulo, motivo, IP y secuencia confirmada.

La aplicación mantiene además Cloud Firestore para sus eventos de auditoría. La RTDB y Firestore tienen funciones diferentes.

## Restricciones

El enlace HTTP local no cifra tráfico. El checksum es una detección básica de alteraciones accidentales, no una firma ni un método de autenticación. Las reglas y cuentas del dispositivo deben revisarse antes de cualquier despliegue real. La conexión Firebase requiere que el WeMos y el teléfono tengan Internet; el AP propio del WeMos no comparte Internet con el teléfono por defecto.
