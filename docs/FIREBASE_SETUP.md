# Configuración Firebase — SistemaControlAcceso

## Arquitectura integrada

El proyecto utiliza dos productos Firebase con responsabilidades distintas:

- **Realtime Database (RTDB):** canal bidireccional Android ↔ WeMos. Android publica comandos en `/comandos/ultimo`; el WeMos los lee, acciona el hardware y confirma en `/acceso/secuenciaComandoConfirmada`. El WeMos publica lecturas en `/sensores`.
- **Cloud Firestore:** bitácora de eventos de apertura/cierre generados por Android. La cola local se conserva hasta confirmar la escritura en Firestore.

El control local HTTP permanece como respaldo cuando Firebase/Internet no está disponible.

## Configuración Android

1. En Firebase Console, registra la app Android con el package exacto `com.example.sistemacontrolacceso`.
2. El archivo `app/google-services.json` ya está incluido y coincide con el proyecto `sistemacontrolacceso-ec360` y el paquete Android `com.example.sistemacontrolacceso`. Es un archivo de configuración con identificadores no secretos; si registras otra app Android o cambias de proyecto, descárgalo de nuevo desde Firebase Console.
3. En Authentication, habilita **Anonymous** para el flujo RTDB de la app y Firestore; habilita Google solo si se utilizará el acceso Google nativo.
4. En Realtime Database, crea una instancia, copia su URL exacta y publícala en `firebase.properties` como `firebase_database_url=...`.
5. Copia `firebase.properties.example` a `firebase.properties`. El archivo real queda ignorado por Git.
6. Android agrega `firebase-database` mediante Firebase BoM. La app intenta primero HTTP local y usa RTDB para comandos/telemetría si está configurado. Si no hay Internet, mantiene HTTP local.

## Configuración del dispositivo WeMos

1. Habilita **Email/Password** en Firebase Authentication.
2. Crea una cuenta exclusiva del dispositivo; usa el correo `wemos-device@example.com` o cambia el mismo correo en reglas y `secrets.h`.
3. Instala en Arduino IDE el ESP8266 Core mediante `http://arduino.esp8266.com/stable/package_esp8266com_index.json`.
4. Instala la biblioteca **FirebaseClient** de Mobizt y **Servo**. La biblioteca anterior Firebase-ESP-Client está obsoleta y ya no recibe mantenimiento.
5. Copia `firmware/WemosDirectFirebase/secrets.example.h` como `secrets.h` en la misma carpeta del sketch. Completa SSID/contraseña de router 2.4 GHz, API key, URL RTDB y credenciales del usuario dispositivo en el archivo local `secrets.h`.
6. Carga `firmware/WemosDirectFirebase/WemosDirectFirebase.ino`. Monitor serie a 115200.

No uses una clave de servicio, token de administrador ni credenciales de cuenta de servicio en Android o ESP8266.

## Reglas Realtime Database

El archivo `firebase.database.rules.json`:
- Permite a usuarios autenticados leer telemetría.
- Solo permite que la cuenta de dispositivo definida por correo escriba `/sensores` y `/acceso`.
- Solo permite que usuarios autenticados escriban comandos con campos y tipos esperados.
- Solo permite que la cuenta del dispositivo lea `/comandos/ultimo`.

Si cambias el correo del usuario de dispositivo, actualiza tanto `firebase.database.rules.json` como `secrets.h` antes de desplegar.

## Reglas Cloud Firestore

`firestore.rules` sigue limitando la bitácora `control_acceso_eventos` a usuarios autenticados y valida el UID y la estructura del evento. La app elimina un evento de la cola local solo después de confirmar el batch.

## Red y modo de operación

El firmware crea la red local `SistemaControlAcceso` (contraseña inicial `12345678`, IP `192.168.4.1`) para HTTP directo. También puede conectarse como estación WiFi a un router/hotspot 2.4 GHz con Internet.

- **Solo AP WeMos:** el teléfono se conecta a `SistemaControlAcceso` y controla por HTTP local. Esta red no provee Internet por defecto; las operaciones Firebase quedan pendientes/no disponibles.
- **Router con Internet:** conecta WeMos y teléfono al mismo router. El Monitor serie muestra la IP STA del WeMos; usa esa IP en el campo de la app. Android y WeMos pueden acceder a RTDB y Firestore.

## Publicar reglas

Después de configurar Firebase CLI con la cuenta propietaria:

```bash
firebase login
firebase use sistemacontrolacceso-ec360
firebase deploy --only database,firestore:rules
```

Revisa siempre que el proyecto activo sea `sistemacontrolacceso-ec360` antes de desplegar.

## Seguridad y límites

- Las reglas RTDB identifican al dispositivo mediante Email/Password y su correo.
- Los comandos llevan un SHA-256 truncado para detectar alteraciones accidentales; no es HMAC ni autentica el hardware. La autorización proviene de Firebase Auth y reglas.
- HTTP local no cifra tráfico. Úsalo solo en red de laboratorio controlada.
- El AP de demostración debe cambiar su contraseña antes de cualquier despliegue.
- La operación Firebase requiere Internet en ambos extremos. La app no puede obtener Internet automáticamente a través del AP propio del ESP8266.
- El firmware directo nuevo corresponde al montaje con sensores/servo conectados al WeMos. El firmware anterior `firmware/WemosFirebase/WemosFirebase.ino` corresponde a una arquitectura distinta de puente UART con Arduino Uno y no debe mezclarse con el montaje directo.
