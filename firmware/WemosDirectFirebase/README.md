# WeMos D1 directo + Android + Firebase Realtime Database

Esta variante corresponde al montaje donde el propio WeMos D1 (ESP8266) lee el HC-SR04 y LDR y acciona el servo y los LED directamente. No necesita Arduino Uno ni UART.

## Dos rutas de comunicación

1. **HTTP local:** Android -> WeMos por la red local. Funciona aunque Internet/Firebase no estén disponibles. Endpoints: \`/estado\`, \`/abrir\`, \`/cerrar\`.
2. **Firebase Realtime Database:** Android publica comandos en \`/comandos/ultimo\`; el WeMos los lee, los ejecuta y confirma en \`/acceso/secuenciaComandoConfirmada\`. También publica sensores en \`/sensores\`.

## Archivos

- \`WemosDirectFirebase.ino\`: firmware para WeMos con sensores y actuadores conectados directamente.
- \`secrets.example.h\`: plantilla local de credenciales.
- Crea una copia llamada \`secrets.h\` y completa los datos. No subas \`secrets.h\` a Git.

## Arduino IDE

1. Agrega el índice del ESP8266 Core: \`http://arduino.esp8266.com/stable/package_esp8266com_index.json\`.
2. Instala **ESP8266 by ESP8266 Community** y selecciona la placa exacta (Wemos D1 R1 / D1 mini según el hardware).
3. Instala las bibliotecas **Firebase ESP Client** (Mobizt) y **Servo**.
4. Copia \`secrets.example.h\` como \`secrets.h\` en la misma carpeta del sketch.
5. Completa SSID/contraseña de un router/hotspot de 2.4 GHz con Internet, API key, URL de Realtime Database y cuenta de dispositivo.
6. Carga el sketch y abre Monitor serie a 115200 baudios.

## Topología Wi-Fi

- El WeMos siempre crea \`SistemaControlAcceso\`, contraseña inicial \`12345678\`, IP \`192.168.4.1\`. Esta ruta permite HTTP directo sin Internet.
- Para Firebase, el WeMos también debe conectarse como estación (STA) a un router/hotspot con Internet.
- Para usar Firebase desde Android, conecta el teléfono a ese mismo router/hotspot (o a Internet móvil si Android la mantiene mientras usa el AP). Cuando el teléfono está conectado al router, usa en la app la IP STA que aparece en el Monitor serie para HTTP local.
- Si el teléfono está conectado directamente al AP del WeMos, usa \`192.168.4.1\`; en esa red no hay Internet por defecto, por lo que los comandos locales HTTP funcionan y la sincronización Firebase puede quedar pendiente.

## Credenciales Firebase

1. Habilita **Email/Password** en Firebase Authentication.
2. Crea una cuenta exclusiva del dispositivo. El correo debe coincidir exactamente con el correo permitido en \`firebase.database.rules.json\` y en \`secrets.h\`.
3. Obtén la API key y la URL real de Realtime Database desde la consola. No inventes la URL: puede terminar en \`firebaseio.com\` o \`firebasedatabase.app\`, según la instancia/región.
4. En \`secrets.h\` configura \`FIREBASE_API_KEY\`, \`FIREBASE_DATABASE_URL\`, \`DEVICE_EMAIL\` y \`DEVICE_PASSWORD\`.

No uses una clave de cuenta de servicio ni credenciales privadas de administrador en el ESP8266.

## Protocolo RTDB

### Android escribe

\`/comandos/ultimo\`

- \`seq\`: secuencia creciente (milisegundos Unix).
- \`comando\`: \`ABRIR\` o \`CERRAR\`.
- \`payload\`: texto vacío por ahora.
- \`timestamp\`: milisegundos Unix.
- \`checksum\`: primeros 8 caracteres de SHA-256 de \`seq|comando|payload|timestamp\`.

### WeMos publica

- \`/sensores\`: \`distancia\`, \`luz\`, \`barrera\`, \`modo\`, \`rssi\`, \`ip\`, \`actualizadoEn\`.
- \`/acceso\`: \`barrera\`, \`barreraAbierta\`, \`anguloServo\`, \`modo\`, \`motivo\`, \`ip\`, \`secuenciaComandoConfirmada\`, \`actualizadoEn\`.

El checksum detecta alteraciones accidentales; no autentica al dispositivo. La autorización real depende de Firebase Authentication y las reglas de RTDB.

## Seguridad eléctrica

- El ECHO del HC-SR04 suele entregar 5 V: usa divisor de tensión o adaptador lógico antes de D2 (ESP8266, 3.3 V).
- Alimenta el servo desde una fuente de 5 V adecuada y une GND de la fuente y del WeMos.
- Comprueba que la salida analógica del divisor LDR no exceda el rango permitido de A0 de tu placa.
- Este prototipo usa HTTP sin cifrado para control local; úsalo solo en una red de laboratorio protegida.
