# Puente Firebase entre WeMos D1 mini y Arduino Uno

Esta variante corresponde al montaje donde:
- Arduino Uno lee el HC-SR04 y la LDR y acciona el servo y los LEDs.
- WeMos D1 mini proporciona Wi-Fi y comunica Firebase Realtime Database con Arduino mediante UART.
- La aplicación Android envía comandos por RTDB y recibe lecturas/confirmaciones.

No mezcles este firmware con \`firmware/WemosDirectFirebase/WemosDirectFirebase.ino\`: ese otro sketch es una variante diferente donde todos los sensores y actuadores se conectan directamente al WeMos.

## Archivos

- \`WemosUnoFirebaseBridge.ino\`: firmware del WeMos D1 mini como puente.
- \`secrets.example.h\`: plantilla de credenciales locales del WeMos.
- \`../../firmware/ArduinoUno/ArduinoUnoControlAcceso.ino\`: firmware del Arduino Uno.

## Conexiones UART

- WeMos D5 (RX) recibe Arduino D11 (TX) mediante divisor de tensión.
- WeMos D6 (TX) va a Arduino D10 (RX).
- Unir GND de Arduino y WeMos.
- UART a 9600 baudios.
- No conectar una salida de 5 V del Uno directamente a una entrada de 3,3 V del ESP8266.

## Arduino IDE

1. Agrega la URL del ESP8266 Core: \`http://arduino.esp8266.com/stable/package_esp8266com_index.json\`.
2. Instala ESP8266 by ESP8266 Community y selecciona Wemos D1 mini.
3. Instala las bibliotecas \`FirebaseClient\` de Mobizt y \`Servo\` (Servo se utiliza en el sketch del Uno).
4. Copia \`secrets.example.h\` como \`secrets.h\` junto al firmware del puente.
5. Completa SSID/contraseña Wi-Fi, API key, URL RTDB y correo/contraseña de la cuenta del dispositivo.
6. Carga \`ArduinoUnoControlAcceso.ino\` en el Uno y \`WemosUnoFirebaseBridge.ino\` en el WeMos.
7. Abre Monitor Serie del WeMos a 115200 baudios.

## Flujo de datos

Android publica en \`/comandos/ultimo\`:
- \`ABRIR\`: el puente envía modo OPEN al Uno.
- \`CERRAR\`: el puente envía modo CLOSED al Uno.
- \`SET_CONFIG\`: el puente lee mode, distanceThreshold, lightThreshold y emergency desde payload.

El Arduino envía telemetría UART con distancia, luz, ángulo del servo, modo, emergencia y secuencia aplicada. El WeMos publica:
- \`/sensores\`: lecturas, modo, RSSI, IP y secuencia Arduino.
- \`/acceso\`: estado de barrera, ángulo, modo, IP y secuencia confirmada por Arduino.

Android espera la confirmación de la secuencia aplicada por el Arduino. No se considera confirmado solo porque el WeMos haya recibido la orden.

## Firebase

1. Habilita Email/Password en Firebase Authentication.
2. Crea un usuario dedicado al dispositivo. El correo debe coincidir con el de las reglas RTDB y \`secrets.h\`.
3. Configura las reglas \`firebase.database.rules.json\` en el proyecto \`sistemacontrolacceso-ec360\`.
4. Usa la URL exacta de Realtime Database en este archivo de configuración.

No uses claves de cuenta de servicio ni credenciales administrativas en el microcontrolador.

## Seguridad

- El ECHO del HC-SR04 suele operar a 5 V; utiliza divisor de tensión o adaptador lógico antes de la entrada del ESP8266 si se conecta al WeMos.
- La UART TX del Arduino Uno es de 5 V y necesita divisor antes del RX del WeMos.
- Alimenta el servo desde una fuente 5 V apropiada y une tierras.
- El ejemplo usa TLS sin validar el certificado para laboratorio; sustituirlo por validación de certificado en producción.
- El checksum es SHA-256 truncado para comprobar integridad básica; no es HMAC ni autentica al dispositivo.
