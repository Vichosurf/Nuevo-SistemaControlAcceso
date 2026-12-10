# Sistema de Control de Acceso OT/IoT

Prototipo académico para supervisar y controlar una barrera de demostración mediante una aplicación Android y un microcontrolador WeMos D1 basado en ESP8266.

**Autor:** Vicente Vega Arroyo · **Asignatura:** Aplicaciones Móviles para IoT (TI3042) · **Institución:** INACAP Osorno  
**Repositorio:** https://github.com/Vichosurf/Nuevo-SistemaControlAcceso.git

> **Actualización al 9 de diciembre de 2026.** Se recibió un nuevo reporte de prueba física del usuario: el Monitor Serie muestra una lectura de distancia de referencia de 999 cm cuando no recibe eco y cambia (por ejemplo, a 20 cm) al acercar un objeto; al acercarlo, la barrera abre, se enciende el LED rojo y el servo se mueve a la posición de apertura; al retirarlo, la barrera cierra y se enciende el LED verde. Este es el registro del mapeo anterior, antes del cambio de LEDs del 9 de diciembre. También se informa que la lectura de la LDR varía (por ejemplo, de 1024 a 400) al cambiar la iluminación o cubrir el sensor. Estas observaciones validan funcionalmente los sensores y la respuesta automática del montaje según el ensayo comunicado. **No se ha verificado con hash o registro de carga que el binario ejecutado corresponda exactamente al último commit de Main-2.** La carga anterior documentada (307.472 bytes y hash verificado) corresponde a una revisión previa. En capturas posteriores del 9 de diciembre, el Monitor Serie muestra 220 cm y 256 cm con `ecos validos: 3/3`, lo que confirma recepción de ecos en esa prueba, pero no acredita una prueba a 20 cm o menos. La LDR aparece en 1024 ADC (extremo alto). La versión vigente del software se ajusta para usar LED verde al abrir y LED rojo al cerrar; esta nueva asignación aún requiere verificación física después de cargar el commit actualizado.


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

La integración está programada. La comunicación física extremo a extremo con Firebase (lectura/escritura RTDB y confirmación de comandos desde Android y WeMos) continúa pendiente de validación.

## Lógica automática de la barrera

El firmware inicia en modo automático y usa el sensor ultrasónico HC-SR04 como condición de proximidad:
- Si detecta un objeto a **20 cm o menos**, abre la barrera de demostración: servo a 90°, LED verde encendido y rojo apagado.
- Cuando deja de detectar un objeto dentro del umbral, mantiene la barrera abierta durante **3 segundos** y luego la cierra: servo a 0°, LED rojo encendido y verde apagado.
- La LDR se conserva para monitoreo ambiental y telemetría; no dispara la apertura automática. El umbral de 20 cm y el retardo de cierre de 3 segundos son valores iniciales y deben calibrarse con el montaje real.
- El control manual utiliza /abrir y /cerrar. La ruta /auto devuelve el firmware al modo automático.
- La aplicación permite seleccionar automático, apertura manual o cierre manual y envía la orden al WeMos por HTTP local; si HTTP no responde, WemosController contempla Firebase RTDB como alternativa.

El umbral de 20 cm y la espera de 3 segundos son parámetros iniciales de demostración. En la prueba informada se observó la apertura al acercar el objeto y el cierre al retirarlo; no se cronometró de forma independiente el retardo exacto de 3 segundos.

## Estado visual de conexión

MainActivity consulta el estado del WeMos aproximadamente cada segundo mientras la pantalla principal está activa. Cuando el dispositivo responde por HTTP local o Firebase, la etiqueta de estado se muestra en verde; si ninguno de los dos canales responde, muestra **WEMOS DESCONECTADO** en rojo. La comprobación se detiene cuando la actividad pasa a pausa.

## Notificaciones Android

MainActivity.kt consulta el estado del WeMos aproximadamente cada segundo mientras la pantalla principal está activa. La primera lectura establece una referencia y las lecturas posteriores generan una notificación cuando cambia el estado:

- Barrera abierta: “LED VERDE: BARRERA ABIERTA”, prioridad alta.
- Barrera cerrada: “LED ROJO: BARRERA CERRADA”, prioridad predeterminada.

El mensaje puede incluir motivo, distancia y valor ADC de luminosidad. El sondeo se detiene cuando la actividad pasa a pausa; esta función no implementa notificaciones push en segundo plano con Firebase Cloud Messaging. El color se deduce del estado lógico informado por el WeMos, no de una medición eléctrica del LED físico. La recepción en un teléfono debe probarse con el permiso POST_NOTIFICATIONS concedido cuando corresponda. El estado verde/rojo de conexión y las notificaciones ya están incorporados en el código, pero no se consideran validados en todos los escenarios hasta realizar ensayos repetibles con el teléfono y el hardware. Para el respaldo Firebase, Android valida que el latido del WeMos (actualizadoEn) sea reciente, dentro de 15 segundos; el firmware requiere sincronizar la hora por NTP para que ese indicador remoto sea confiable.

## Estado de validación

| Prueba | Estado |
|---|---|
| Compilación firmware | Correcta, según resultado informado de Arduino IDE. |
| Carga de revisión anterior | Transferencia verificada: COM9, 4 MB detectados, 307.472 bytes, 100 %, hash verificado. No corresponde a la última revisión automática. |
| Compilar y cargar revisión automática actual | No verificado contra el commit exacto de Main-2; el usuario informa que tiene firmware ejecutándose y probó la lógica automática. |
| Inicio / Monitor Serie | Validado por reporte del usuario: aparecen lecturas de distancia y LDR y se observa la respuesta de actuadores. |
| HC-SR04 | Validado en prueba informada: 999 cm cuando no hay eco y cambio de lectura (ejemplo 20 cm) al acercar un objeto. |
| LDR | Validado en prueba informada: la lectura cambia con la iluminación/cobertura (ejemplos comunicados: 1024 y 400). |
| Modo automático, servo y LEDs | La lógica vigente en código queda configurada para abrir a 90° con LED verde y cerrar a 0° con LED rojo. Falta probar físicamente esta asignación después de cargar el commit actualizado. |
| Ángulo de cierre del servo | Se conserva 0° al cerrar y 90° al abrir: son dos posiciones distintas necesarias para producir el movimiento. |
| Wi-Fi AP/STA | Pendiente de respuesta de red reproducible. |
| HTTP /estado, /abrir y /cerrar | Pendiente de evidencia específica de endpoints. |
| Firebase RTDB extremo a extremo | Pendiente de prueba desde Android/WeMos y publicación de reglas. |
| Notificaciones Android | Código incorporado; prueba en dispositivo pendiente. |

Las pruebas de sensores y automatización se registran como realizadas según el reporte del usuario, no como una certificación independiente. La identidad exacta del firmware cargado frente al commit de Main-2, la validación de Firebase y la medición exacta del ángulo de cierre siguen pendientes.

### Diagnóstico reciente de sensores (captura del Monitor Serie)

En la captura compartida posteriormente se observa el formato antiguo `[ESTADO]`, con distancia `999 cm`, LDR `1024` y modo `manual_abierta`. Ese formato no coincide con el diagnóstico `[SENSORES]` de la revisión actual del firmware; por tanto, la captura no demuestra que el último commit se haya cargado en la placa. En ella, además, el control está en modo manual, por lo que no sirve para comprobar la reacción automática hasta seleccionar `AUTO`.

La revisión actual incorpora diagnóstico adicional sin cambiar pines ni lógica de barrera: imprime los tres tiempos ECHO en microsegundos y cuántos ecos fueron válidos. Si los tres tiempos aparecen como `0`, el ESP8266 no está recibiendo pulsos ECHO válidos en D2. También imprime A0 y advierte cuando la lectura está en el extremo alto (1023 o más). Una lectura alta por sí sola no demuestra que la LDR esté averiada; se debe comprobar el divisor y la tensión de A0.

La actualización de código no sustituye la verificación del cableado ni prueba físicamente el montaje. En el HC-SR04, comprobar que ECHO no aplique 5 V directamente a D2: el ESP8266 utiliza lógica de 3,3 V.

### Evidencia del 9 de diciembre y comportamiento vigente

Las capturas más recientes del Monitor Serie muestran distancias de 220 cm y 256 cm y tres ecos válidos por medición (3/3). Esto indica que el HC-SR04 sí recibió respuestas en esa prueba y que el valor 999 no aparece en esas lecturas. No se muestra una medición de 20 cm o menos, por lo que la apertura automática a ese umbral todavía debe comprobarse con el montaje.

La misma captura muestra LDR = 1024 ADC, en el extremo alto. La LDR no participa en la lógica de apertura; su lectura solo se informa como telemetría. El valor elevado queda como observación pendiente de revisar en el divisor de la LDR y en la entrada A0.

**Comportamiento implementado en el último cambio de Main-2:**
- Objeto detectado a 20 cm o menos: barrera abierta, servo solicitado a 90°, LED verde encendido y LED rojo apagado.
- Objeto fuera del umbral: se espera 3 segundos desde la última detección cercana y luego se cierra, servo solicitado a 0°, LED rojo encendido y LED verde apagado.
- La aplicación Android refleja la misma asignación en los indicadores y las notificaciones.

La captura de hardware no muestra el ciclo completo de apertura y cierre con ambas señales. Por ello, este comportamiento describe lo configurado en el código y no una validación física del último commit. La posición cerrada es 0°; utilizar 90° tanto para abrir como para cerrar no produciría un cambio de posición del servo.

### Lectura de la LDR (escala visual de brillo)

El firmware directo lee A0 mediante ocho muestras promediadas. Conserva el dato ADC bruto en `luzAdc` para diagnóstico y publica en `luz` un nivel visual normalizado de 200 a 850, que es el valor mostrado por Android. La calibración inicial utiliza las observaciones previas del montaje: aproximadamente 400 ADC con la LDR cubierta se convierte en 200; 1023 ADC con mayor iluminación se convierte en 850. Los valores intermedios aumentan proporcionalmente. La LDR solo se monitorea y no interviene en la apertura automática del firmware directo.

Si al cubrir y descubrir la fotorresistencia el campo `ADC bruto A0` permanece idéntico (por ejemplo, 1023 en ambas condiciones), ningún ajuste de escala puede crear una variación real: será necesario comprobar el divisor de la LDR, el cableado y la tensión presente en A0. La escala visual no sustituye esa señal física; por eso Serial Monitor conserva tanto el ADC bruto como el brillo normalizado.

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

- docs/ESTADO_IMPLEMENTACION_2026-12-01.md: avance, registro de carga, pruebas físicas informadas el 6 de diciembre de 2026 y matriz de validación.
- CONFIGURACION_FIREBASE.md e INTEGRACION_FIREBASE.md: configuración y flujo de Firebase.
- docs/capturas/ y docs/evidencia/: capturas y evidencia del montaje.
- El informe de factibilidad actualizado en Word se entrega como archivo independiente junto con esta actualización.
