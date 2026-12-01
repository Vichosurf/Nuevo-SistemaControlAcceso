# Estado de implementación y plan de validación

**Proyecto:** Sistema de Control de Acceso OT/IoT  
**Fecha de corte:** 1 de diciembre de 2026  
**Rama revisada:** main

## 1. Avances identificados en el código

### Firmware integrado
Archivo: firmware/WemosDirectFirebase/WemosDirectFirebase.ino

El firmware está preparado para WeMos D1/ESP8266 con:
- Servidor HTTP local y rutas /estado, /abrir y /cerrar.
- Punto de acceso y conexión STA a router Wi-Fi de 2,4 GHz (modo AP+STA).
- HC-SR04 en D1/D2, LDR en A0, servo en D5, LED verde en D6 y LED rojo en D7.
- Firebase Realtime Database a través de FirebaseClient (Mobizt).
- Telemetría en /sensores, estado en /acceso y lectura de órdenes en /comandos/ultimo.
- Secuencia de comandos, confirmación y checksum SHA-256 truncado.

Se corrigió la construcción del checksum para ESP8266: String::toUpperCase() modifica la cadena y devuelve void; por ello, el resultado se actualiza en una variable String separada.

### Aplicación Android
- Gradle declara versionName 1.2 y versionCode 3.
- WemosController intenta primero HTTP local y contempla RTDB como alternativa.
- MainActivity.kt consulta el estado mientras la actividad está reanudada. Si el WeMos responde, muestra estado conectado en verde; si HTTP y RTDB no responden, muestra DESCONECTADO en rojo.
- El selector de operación envía al WeMos los modos AUTO, ABRIR y CERRAR por HTTP o Firebase, según la disponibilidad.
- Se incorporó detección de cambios abierto/cerrado y notificación mediante NotificationHelper.
- Abierta: LED ROJO: BARRERA ABIERTA. Cerrada: LED VERDE: BARRERA CERRADA.
- POST_NOTIFICATIONS está declarado en el manifiesto y el helper evita enviar la notificación cuando falta el permiso requerido.

La lógica de notificaciones no sondea cuando la actividad pasa a pausa y no sustituye una solución push en segundo plano. La app infiere rojo/verde del estado lógico recibido; no mide el estado eléctrico del LED.

## 2. Lógica automática incorporada

El firmware inicia en modo automático:
- Abre si la distancia HC-SR04 es válida y menor o igual a 20 cm.
- Al abrir, solicita 90° al servo, enciende LED rojo y apaga LED verde.
- Si no hay detección dentro del umbral, espera 3 segundos y cierra; solicita 0°, enciende LED verde y apaga LED rojo.
- La LDR se publica como lectura ambiental, pero no participa en la decisión de apertura automática.
- /abrir y /cerrar establecen control manual; /auto devuelve al modo automático.
- Los comandos Firebase compatibles son ABRIR, CERRAR y AUTO.
- Para validar estado remoto, el firmware publica actualizadoEn con hora epoch sincronizada por NTP; Android solo considera vigente un latido de hasta 15 segundos. Si no hay hora sincronizada o el latido vence, Firebase no debe mostrar el dispositivo como conectado.

La aplicación Android envía el modo seleccionado al controlador WeMos. El estado de conexión se presenta en verde cuando una consulta obtiene respuesta y en rojo como WEMOS DESCONECTADO cuando no hay respuesta de ninguno de los canales configurados.

**Advertencia de validación:** la lógica se encuentra incorporada en código; su comportamiento físico con objeto cercano/alejado debe probarse y documentarse antes de marcarlo como aprobado.

## 3. Registro comunicado de compilación y carga

| Elemento | Resultado informado |
|---|---|
| Entorno | Arduino IDE |
| Puerto | COM9 |
| Placa / chip | WeMos D1; ESP8266EX |
| Cristal | 26 MHz |
| Flash detectada | 4 MB |
| Datos escritos | 307.472 bytes, 100 % |
| Verificación | Hash of data verified |
| Finalización | Hard resetting via RTS pin... |
| Resultado | Transferencia y verificación de escritura completadas |

**Límite de la evidencia:** el registro corresponde a una revisión anterior del firmware. Acredita la transferencia de esa versión, pero no que la revisión actual con automatización por proximidad, /auto y marcas de tiempo NTP haya sido compilada o cargada.

## 4. Diagnóstico pendiente del Monitor Serie

Después de la carga, el Monitor Serie se abrió a 115200 baudios y se pulsó RESET, pero no se observaron mensajes. La causa no está determinada. Repetir la comprobación con el circuito aislado y revisar puerto, cable USB de datos, velocidad y reinicio:

1. Desconectar temporalmente servo y sensores, dejando solo la placa por USB.
2. Confirmar COM9 y abrir Monitor Serie a 115200 baudios.
3. Pulsar RESET y registrar si aparecen mensajes de setup().
4. Si sigue en blanco, probar 74880 baudios solo para revisar el mensaje de arranque de la ROM. Ese mensaje no demuestra que el sketch haya iniciado.
5. Revisar cable USB de datos, puerto físico y selección de placa; volver a cargar y repetir.

## 5. Matriz de pruebas

| ID | Prueba | Estado | Evidencia necesaria para cerrar |
|---|---|---|---|
| FW-01 | Compilación firmware | Correcta, informada | Salida de compilación sin errores. |
| FW-02 | Carga de revisión anterior | Correcta, informada | Registro Hash of data verified; no corresponde a la última revisión. |
| FW-03 | Compilar y cargar revisión actual | Pendiente | Cargar la versión de main con proximidad a 20 cm, cierre en 3 s, /auto y latido NTP. |
| FW-04 | Inicio de revisión actual | Pendiente | Mensajes serie después de RESET y de cargar el código actualizado. |
| NET-01 | Asociación AP y STA | Pendiente | IP AP, IP del router y mensajes de conexión. |
| HTTP-01 | Consulta /estado | Pendiente | Respuesta HTTP 200 y JSON válido. |
| ACT-01 | /abrir y /cerrar | Pendiente | Respuesta JSON, movimiento de servo y cambio de salidas LED. |
| AUTO-01 | Objeto a 20 cm o menos | Código incorporado; prueba física pendiente | Registro de distancia, servo a 90°, LED rojo ON y verde OFF. |
| AUTO-02 | Objeto se aleja a más de 20 cm | Código incorporado; prueba física pendiente | Tras 3 s sin detección, servo a 0°, LED verde ON y rojo OFF. |
| AUTO-03 | Selector Auto/Manual en Android | Código incorporado; prueba en dispositivo pendiente | Verificar que AUTO/ABRIR/CERRAR cambia el modo físico del WeMos. |
| NET-02 | Estado conexión en Android | Código incorporado; prueba de desconexión pendiente | Verde cuando recibe estado; rojo y texto DESCONECTADO si no responde HTTP ni RTDB. |
| SEN-01 | HC-SR04 | Pendiente | Lecturas repetibles contra distancias de referencia. |
| SEN-02 | LDR | Pendiente | Registro ADC en varias condiciones de iluminación. |
| FB-01 | Firebase RTDB | Pendiente | Telemetría y estado visibles en RTDB con confirmación de secuencia. |
| AND-01 | Notificación roja/verde | Código incorporado; ejecución pendiente | Notificación recibida cuando cambia el estado informado por el WeMos. |
| AND-02 | Permiso de notificaciones | Pendiente | Confirmar recepción con permiso concedido y comportamiento cuando se deniega. |
| E2E-01 | Android–WeMos–Firebase | Pendiente | Registro continuo desde la acción en app hasta la respuesta física y la confirmación RTDB. |

## 6. Seguridad y configuración local

- Mantener secrets.h, firebase.properties y google-services.json fuera del repositorio.
- No publicar contraseñas, claves de dispositivo ni datos de acceso.
- Cambiar la contraseña de demostración del punto de acceso antes de salir del laboratorio.
- No utilizar setInsecure() en producción; habilitar validación del certificado TLS.
- No considerar el checksum truncado como autenticación ni como protección completa contra repetición.
- Mantener el prototipo fuera de sistemas de acceso reales o críticos hasta completar evaluación de riesgos, protecciones eléctricas y pruebas funcionales.
