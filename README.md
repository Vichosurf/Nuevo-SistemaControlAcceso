# Sistema de Control de Acceso OT/IoT

Prototipo académico para supervisar y controlar una barrera de demostración mediante una aplicación Android y un microcontrolador WeMos D1 basado en ESP8266.

**Autor:** Vicente Vega Arroyo · **Asignatura:** Aplicaciones Móviles para IoT (TI3042) · **Institución:** INACAP Osorno  
**Repositorio:** https://github.com/Vichosurf/Nuevo-SistemaControlAcceso.git

> **Estado al 1 de diciembre de 2026.** Una revisión anterior del firmware fue compilada y cargada a la WeMos: el registro comunicó 307.472 bytes escritos al 100 % y “Hash of data verified”. El Monitor Serie quedó en blanco tras el reinicio. Después se incorporó en Git una nueva revisión con control automático por proximidad, ruta /auto, indicador de conexión y validación de latido Firebase. **Esta revisión más reciente aún debe compilarse y cargarse nuevamente en la placa**; el registro de carga anterior no corresponde a esta versión.

## Arquitectura

- **Android:** Kotlin, Android Studio y vistas XML. Gradle declara versionName 1.2 y versionCode 3.
- **Microcontrolador:** WeMos D1 / ESP8266.
- **Sensores:** HC-SR04 en D1/D2 y LDR en A0.
- **Salidas:** servo en D5, LED verde en D6 y LED rojo en D7.
- **Comunicación:** HTTP local en puerto 80 y flujo preparado para Firebase Realtime Database.

### Endpoints del firmware

| Ruta | Función |
|---|---|
| /estado | Devuelve el estado y lecturas en JSON. |
| /abrir | Solicita apertura de la barrera de demostración. |
| /cerrar | Solicita cierre manual de la barrera de demostración. |
| /auto | Devuelve el control al modo automático por proximidad. |

El firmware trabaja en modo AP+STA: crea un punto de acceso local (IP de referencia 192.168.4.1) e intenta asociarse a un router de 2,4 GHz. El punto de acceso local no entrega Internet por sí mismo.

### Firebase RTDB

La estructura de datos definida por el código utiliza:
- /comandos/ultimo: comandos, secuencia, payload, timestamp y checksum.
- /sensores: distancia, luminosidad, estado lógico y datos de conexión.
- /acceso: estado de barrera, ángulo solicitado, motivo y secuencia confirmada.

La integración está programada, pero su comunicación física extremo a extremo sigue pendiente de validación.

## Lógica automática de la barrera

El firmware inicia en modo automático y usa el sensor ultrasónico HC-SR04 como condición de proximidad:
- Si detecta un objeto a **20 cm o menos**, abre la barrera de demostración: servo a 90°, LED rojo encendido y verde apagado.
- Cuando deja de detectar un objeto dentro del umbral, mantiene la barrera abierta durante **3 segundos** y luego la cierra: servo a 0°, LED verde encendido y rojo apagado.
- La LDR se conserva para monitoreo ambiental y telemetría; no dispara la apertura automática. El umbral de 20 cm y el retardo de cierre de 3 segundos son valores iniciales y deben calibrarse con el montaje real.
- El control manual utiliza /abrir y /cerrar. La ruta /auto devuelve el firmware al modo automático.
- La aplicación permite seleccionar automático, apertura manual o cierre manual y envía la orden al WeMos por HTTP local; si HTTP no responde, WemosController contempla Firebase RTDB como alternativa.

El umbral de 20 cm y la espera de 3 segundos son parámetros iniciales de demostración. Deben calibrarse con el montaje real antes de extraer conclusiones sobre precisión o seguridad.

## Estado visual de conexión

MainActivity consulta el estado del WeMos aproximadamente cada segundo mientras la pantalla principal está activa. Cuando el dispositivo responde por HTTP local o Firebase, la etiqueta de estado se muestra en verde; si ninguno de los dos canales responde, muestra **WEMOS DESCONECTADO** en rojo. La comprobación se detiene cuando la actividad pasa a pausa.

## Notificaciones Android

MainActivity.kt consulta el estado del WeMos aproximadamente cada segundo mientras la pantalla principal está activa. La primera lectura establece una referencia y las lecturas posteriores generan una notificación cuando cambia el estado:

- Barrera abierta: “LED ROJO: BARRERA ABIERTA”, prioridad alta.
- Barrera cerrada: “LED VERDE: BARRERA CERRADA”, prioridad predeterminada.

El mensaje puede incluir motivo, distancia y valor ADC de luminosidad. El sondeo se detiene cuando la actividad pasa a pausa; esta función no implementa notificaciones push en segundo plano con Firebase Cloud Messaging. El color se deduce del estado lógico informado por el WeMos, no de una medición eléctrica del LED físico. La recepción en un teléfono debe probarse con el permiso POST_NOTIFICATIONS concedido cuando corresponda. El estado verde/rojo de conexión y las notificaciones ya están incorporados en el código, pero no se consideran validados en todos los escenarios hasta realizar ensayos repetibles con el teléfono y el hardware. Para el respaldo Firebase, Android valida que el latido del WeMos (actualizadoEn) sea reciente, dentro de 15 segundos; el firmware requiere sincronizar la hora por NTP para que ese indicador remoto sea confiable.

## Estado de validación

| Prueba | Estado |
|---|---|
| Compilación firmware | Correcta, según resultado informado de Arduino IDE. |
| Carga de revisión anterior | Transferencia verificada: COM9, 4 MB detectados, 307.472 bytes, 100 %, hash verificado. No corresponde a la última revisión automática. |
| Compilar y cargar revisión automática actual | Pendiente: compilar y transferir la versión con proximidad, modo /auto y latido NTP. |
| Inicio de revisión actual | Pendiente: revisar mensajes serie después de la nueva carga. |
| Wi-Fi AP/STA | Pendiente de respuesta de red reproducible. |
| HTTP /estado, /abrir y /cerrar | Pendiente. |
| HC-SR04, LDR, servo y LED físicos | Pendiente de pruebas y mediciones. |
| Firebase RTDB extremo a extremo | Pendiente. |
| Notificaciones Android | Código incorporado; prueba en dispositivo pendiente. |

La carga verificada acredita escritura del programa en flash, no que el firmware haya iniciado ni que los componentes estén funcionando.

## Preparación del firmware

Archivo principal: firmware/WemosDirectFirebase/WemosDirectFirebase.ino  
Ejemplo de configuración: firmware/WemosDirectFirebase/secrets.example.h

1. Copiar secrets.example.h como secrets.h.
2. Completar localmente los parámetros de Wi-Fi y Firebase.
3. Instalar el núcleo ESP8266 y las bibliotecas requeridas, incluida FirebaseClient de Mobizt y Servo.
4. Seleccionar la placa WeMos compatible en Arduino IDE y cargar el firmware.
5. Abrir Monitor Serie a 115200 baudios y registrar los mensajes de inicio antes de probar los endpoints.

No agregar secrets.h, firebase.properties, google-services.json, contraseñas ni credenciales al repositorio. Estos archivos locales deben permanecer excluidos mediante .gitignore. Cambiar la contraseña del punto de acceso de demostración antes de utilizar el equipo fuera del laboratorio.

## Precauciones eléctricas y de seguridad

- El ESP8266 utiliza lógica de 3,3 V. Si ECHO del HC-SR04 entrega 5 V, reducir el nivel antes de D2.
- Verificar el máximo permitido de A0 para la revisión exacta de la placa.
- Alimentar el servo con una fuente adecuada y mantener GND común; no usar la salida de 3,3 V del WeMos.
- Mantener el HTTP local en una red de laboratorio; no exponerlo a Internet.
- El firmware de demostración deshabilita la validación del certificado TLS mediante setInsecure(); no es aceptable para producción.
- El checksum truncado no sustituye autenticación criptográfica ni evita por sí solo la repetición de comandos.

Este proyecto se mantiene como prototipo académico. No se declara certificado ni conforme integralmente con ISO/IEC 27001, ISO/IEC 27400 o ISA/IEC 62443 y no debe operar barreras reales ni accesos críticos.

## Documentación

- docs/ESTADO_IMPLEMENTACION_2026-12-01.md: avance, registro de carga y matriz de pruebas.
- CONFIGURACION_FIREBASE.md e INTEGRACION_FIREBASE.md: configuración y flujo de Firebase.
- docs/capturas/ y docs/evidencia/: capturas y evidencia del montaje.
- El informe de factibilidad actualizado en Word se entrega como archivo independiente junto con esta actualización.
