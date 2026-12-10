# Estado de implementación y plan de validación

**Proyecto:** Sistema de Control de Acceso OT/IoT  
**Actualización de pruebas:** 6 de diciembre de 2026  
**Rama revisada:** Main-2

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
- Abierta: LED VERDE: BARRERA ABIERTA. Cerrada: LED ROJO: BARRERA CERRADA.
- POST_NOTIFICATIONS está declarado en el manifiesto y el helper evita enviar la notificación cuando falta el permiso requerido.

La lógica de notificaciones no sondea cuando la actividad pasa a pausa y no sustituye una solución push en segundo plano. La app infiere rojo/verde del estado lógico recibido; no mide el estado eléctrico del LED.

## 2. Lógica automática incorporada

El firmware inicia en modo automático:
- Abre si la distancia HC-SR04 es válida y menor o igual a 20 cm.
- Al abrir, solicita 90° al servo, enciende LED verde y apaga LED rojo.
- Si no hay detección dentro del umbral, espera 3 segundos y cierra; solicita 0°, enciende LED rojo y apaga LED verde.
- La LDR se publica como lectura ambiental, pero no participa en la decisión de apertura automática.
- /abrir y /cerrar establecen control manual; /auto devuelve al modo automático.
- Los comandos Firebase compatibles son ABRIR, CERRAR y AUTO.
- Para validar estado remoto, el firmware publica actualizadoEn con hora epoch sincronizada por NTP; Android solo considera vigente un latido de hasta 15 segundos. Si no hay hora sincronizada o el latido vence, Firebase no debe mostrar el dispositivo como conectado.

La aplicación Android envía el modo seleccionado al controlador WeMos. El estado de conexión se presenta en verde cuando una consulta obtiene respuesta y en rojo como WEMOS DESCONECTADO cuando no hay respuesta de ninguno de los canales configurados.

**Resultado comunicado el 6 de diciembre (versión anterior del mapeo de LEDs):** el usuario informó que realizó una prueba física y observó que al acercar un objeto la distancia cambia en el Monitor Serie (ejemplo comunicado: 20 cm), la barrera abre, el LED rojo se enciende y el servo se desplaza a la posición de apertura. Al retirar el objeto, la barrera cierra y se enciende el LED verde. También informa que la lectura LDR cambia con la iluminación/cobertura (ejemplos: 1024 y 400). Por tanto, HC-SR04, LDR y respuesta automática se registran como validados funcionalmente según este reporte. No se dispone aquí de un registro medido del tiempo de cierre ni de una captura que permita verificar el ángulo físico exacto del servo.

## 3. Registro de pruebas físicas informado el 6 de diciembre de 2026

Los siguientes resultados fueron comunicados por el usuario después de probar el montaje con Arduino IDE y el Monitor Serie:

| Elemento | Comportamiento observado / informado | Estado |
|---|---|---|
| HC-SR04 sin eco | El Monitor Serie muestra 999 cm cuando no se recibe eco del sensor. En el firmware, 999 es el valor de sustitución cuando pulseIn() agota el tiempo de espera. | Validado funcionalmente |
| HC-SR04 con objeto cercano | Al acercar un objeto, la lectura cambia; el ejemplo informado fue 20 cm. | Validado funcionalmente |
| Apertura automática (prueba del 6 dic, mapeo anterior) | En la versión probada entonces, al acercar el objeto se encendió el LED rojo y el firmware solicitó 90°. | Registro histórico; no valida el mapeo de LEDs actualizado el 9 dic |
| Cierre automático (prueba del 6 dic, mapeo anterior) | En la versión probada entonces, al retirar el objeto la barrera se cerró y se encendió el LED verde. | Registro histórico; no valida el mapeo de LEDs actualizado el 9 dic |
| LDR | Al cambiar la iluminación o cubrir el sensor, la lectura cambia; ejemplos comunicados: 1024 y 400. | Validado funcionalmente |

**Precisión sobre el servo:** el código de Main-2 ordena 90° al abrir y 0° al cerrar. En la descripción del ensayo, el usuario escribió que al cerrar el servo “gira de vuelta a 90°”. Se registra como comprobado el movimiento de cierre de la barrera y el cambio al LED verde, pero el ángulo final debe cotejarse con la posición física y el código; no se afirma que el cierre sea a 90°.

**Alcance de la evidencia:** estos resultados corresponden a la prueba física comunicada por el usuario, no a una medición independiente. No se informó el cronometraje del retardo exacto de 3 segundos. Tampoco se adjuntó un hash de compilación/carga que permita asegurar que el programa en la placa sea idéntico al commit actual de Main-2.

## 4. Registro comunicado de compilación y carga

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

**Límite de la evidencia:** el registro de carga detallado corresponde a una revisión anterior del firmware. El nuevo reporte de funcionamiento acredita que un firmware con la lógica automática está ejecutándose en la placa, pero no aporta un hash de compilación/carga que lo vincule inequívocamente al último commit de Main-2.

## 5. Diagnóstico histórico del Monitor Serie

En una prueba anterior, después de la carga, el Monitor Serie se abrió a 115200 baudios y se pulsó RESET, pero no se observaron mensajes. Ese diagnóstico queda superado parcialmente por el nuevo reporte del 6 de diciembre de 2026, en el que el usuario sí observa las lecturas de distancia y LDR. Si vuelve a presentarse una pantalla en blanco, revisar puerto, cable USB de datos, velocidad y reinicio:

1. Desconectar temporalmente servo y sensores, dejando solo la placa por USB.
2. Confirmar COM9 y abrir Monitor Serie a 115200 baudios.
3. Pulsar RESET y registrar si aparecen mensajes de setup().
4. Si sigue en blanco, probar 74880 baudios solo para revisar el mensaje de arranque de la ROM. Ese mensaje no demuestra que el sketch haya iniciado.
5. Revisar cable USB de datos, puerto físico y selección de placa; volver a cargar y repetir.

## 6. Matriz de pruebas

| ID | Prueba | Estado | Evidencia necesaria para cerrar |
|---|---|---|---|
| FW-01 | Compilación firmware | Correcta, informada | Salida de compilación sin errores. |
| FW-02 | Carga de revisión anterior | Correcta, informada | Registro Hash of data verified; no corresponde a la última revisión. |
| FW-03 | Firmware automático actual en ejecución | Parcial: la prueba física informa la lógica automática activa; no se ha cotejado el binario con el commit exacto de Main-2. | Registrar versión/commit compilado y guardar salida de carga asociada a ese código. |
| FW-04 | Inicio y Monitor Serie | Validado por reporte de usuario. | Conservar captura con las lecturas y mensajes de estado. |
| NET-01 | Asociación AP y STA | Pendiente | IP AP, IP del router y mensajes de conexión. |
| ACT-01 | Actuación automática de servo y LEDs | Lógica del código actualizada: apertura 90° con LED verde; cierre 0° con LED rojo. | Pendiente validar físicamente después de cargar el commit del 9 dic. |
| HTTP-01 | Consulta /estado y endpoints manuales | Pendiente | Registrar respuesta HTTP 200 y JSON de /estado, /abrir y /cerrar. |
| AUTO-01 | Objeto cercano (umbral configurado: 20 cm) | El sensor ya muestra ecos válidos a distancias largas; apertura a ≤20 cm no aparece en la evidencia del 9 dic. | Probar con objeto a 20 cm o menos y registrar servo 90° y LED verde. |
| AUTO-02 | Retiro del objeto y cierre | Validado funcionalmente según prueba informada; retardo exacto no cronometrado. | Medir los 3 s y documentar posición de cierre del servo (el código solicita 0°). |
| AUTO-03 | Selector Auto/Manual en Android | Código incorporado; prueba en dispositivo pendiente | Verificar que AUTO/ABRIR/CERRAR cambia el modo físico del WeMos. |
| NET-02 | Estado conexión en Android | Código incorporado; prueba de desconexión pendiente | Verde cuando recibe estado; rojo y texto DESCONECTADO si no responde HTTP ni RTDB. |
| SEN-01 | HC-SR04 | Validado funcionalmente según reporte: 999 cm sin eco y valor variable (ejemplo 20 cm) con objeto cercano. | Tomar varias distancias de referencia para comprobar precisión. |
| SEN-02 | LDR | Validado funcionalmente según reporte: lectura variable con luz/cobertura (ejemplos 1024 y 400). | Registrar varias condiciones y verificar el rango ADC esperado. |
| FB-01 | Firebase RTDB | Pendiente | Telemetría y estado visibles en RTDB con confirmación de secuencia. |
| AND-01 | Notificación roja/verde | Código incorporado; ejecución pendiente | Notificación recibida cuando cambia el estado informado por el WeMos. |
| AND-02 | Permiso de notificaciones | Pendiente | Confirmar recepción con permiso concedido y comportamiento cuando se deniega. |
| E2E-01 | Android–WeMos–Firebase | Pendiente | Registro continuo desde la acción en app hasta la respuesta física y la confirmación RTDB. |

## 7. Seguridad y configuración local

- Mantener secrets.h, firebase.properties y google-services.json fuera del repositorio.
- No publicar contraseñas, claves de dispositivo ni datos de acceso.
- Cambiar la contraseña de demostración del punto de acceso antes de salir del laboratorio.
- No utilizar setInsecure() en producción; habilitar validación del certificado TLS.
- No considerar el checksum truncado como autenticación ni como protección completa contra repetición.
- Mantener el prototipo fuera de sistemas de acceso reales o críticos hasta completar evaluación de riesgos, protecciones eléctricas y pruebas funcionales.


## 8. Diagnóstico adicional por captura del Monitor Serie

En una captura posterior del Monitor Serie se observan repetidamente `Distancia: 999 cm`, `LDR: 1024`, `Barrera: abierta` y `Modo: manual_abierta`. La captura utiliza el prefijo `[ESTADO]`, mientras que la revisión actual del firmware en Main-2 informa con el prefijo `[SENSORES]` e incorpora datos de diagnóstico. Por ello, la evidencia visual no permite confirmar que esa placa tuviera cargada la última versión del repositorio.

El estado `manual_abierta` significa que el control manual estaba activo en esa captura. Para comprobar la lógica automática se debe seleccionar AUTO en la aplicación o solicitar la ruta HTTP `/auto`; este paso no corrige ni explica por sí mismo la lectura 999.

### Diagnóstico agregado al firmware en Main-2

Sin cambiar los pines, las conexiones definidas ni la lógica de apertura/cierre, se agregó:
- Registro de la duración de los tres intentos ECHO en microsegundos.
- Conteo de ecos válidos de 0 a 3 por ciclo de medición.
- Mensaje de diagnóstico cuando no se recibe ningún eco válido en D2.
- Advertencia serial cuando la lectura A0 de la LDR se encuentra en el extremo alto (1023 o más).

Interpretación de la nueva salida:
- `ECHO us: 0 / 0 / 0` y `ecos validos: 0/3`: el microcontrolador no detectó pulsos ECHO válidos. La causa puede estar en alimentación, GND común, cableado TRIG/ECHO, sensor, rango/posición del objeto o nivel lógico.
- Tiempos ECHO distintos de cero pero `ecos validos: 0/3`: el pulso recibido no se convirtió en una distancia dentro del rango configurado (2–400 cm).
- A0 en 1023 o más: la entrada está en el extremo alto de lectura; revisar el divisor resistivo de la LDR y la tensión que llega a A0. No se debe cambiar el valor por software para ocultar una posible saturación.

**Precaución eléctrica:** ECHO del HC-SR04 puede entregar 5 V y los GPIO del ESP8266 son de lógica 3,3 V. Antes de mantener la conexión a D2, verificar que la señal ECHO esté adaptada al nivel admitido por la placa. No se afirma que la fotografía permita identificar el valor de las resistencias ni confirmar esa adaptación.

**Estado de la incidencia:** lectura 999 persistente y lectura LDR en el extremo alto siguen pendientes de resolución física. La modificación de software agrega información para aislar la causa; no equivale a una reparación ni a una prueba de funcionamiento. La carga del commit actualizado y la comprobación posterior en Monitor Serie deben registrarse como evidencia separada.


## 9. Revisión de capturas del 9 de diciembre de 2026 y comportamiento vigente

### Evidencia observada

Las capturas aportadas el 9 de diciembre muestran en el Monitor Serie:
- Distancia de 220 cm en una lectura y 256 cm en lecturas posteriores.
- Duraciones ECHO distintas de cero (por ejemplo, alrededor de 12.8–15.0 ms).
- Tres ecos válidos de tres intentos (3/3).
- Lectura LDR de 1024 ADC, acompañada por la advertencia de lectura en el extremo alto.

**Conclusión basada en estas capturas:** el HC-SR04 sí está recibiendo ecos en esas mediciones; no aparece 999 en las líneas mostradas. No obstante, 220–256 cm está por encima del umbral de 20 cm y las capturas no muestran que se haya probado una aproximación a 20 cm o menos. Tampoco muestran por sí solas el ciclo físico completo del servo.

La LDR permanece en 1024 ADC en las capturas. La LDR no interviene en la decisión de apertura y su lectura solo se publica como telemetría. El valor queda pendiente de revisión del divisor resistivo y de la tensión presente en A0; no se considera corregido por esta actualización.

La fotografía del material opcional muestra un LCD de caracteres. No se incorpora al proyecto porque no es necesario para el comportamiento solicitado de proximidad, servo y LEDs y no existe una conexión definida en el firmware para ese módulo.

### Comportamiento vigente configurado en el código

La actualización solicitada cambia la asignación de LEDs para que coincida con el comportamiento especificado:
- **Apertura:** distancia válida menor o igual a 20 cm; servo solicitado a 90°; LED verde encendido; LED rojo apagado.
- **Cierre:** cuando el objeto deja de estar dentro del umbral durante 3 segundos; servo solicitado a 0°; LED rojo encendido; LED verde apagado.
- La misma asignación se aplica a comandos manuales de apertura/cierre.
- MainActivity muestra y notifica los mismos colores que el firmware.
- Se mantiene el HC-SR04 en D1/D2, LDR en A0, servo en D5, LED verde en D6 y LED rojo en D7.

**Aclaración sobre el ángulo:** el servo debe recibir posiciones distintas para abrir y cerrar. Se mantiene 90° para abrir y 0° para cerrar, tal como ya estaba implementado. Si se enviara 90° en ambos estados, no habría giro de regreso.

### Estado de validación posterior al cambio

| Prueba | Evidencia disponible | Estado |
|---|---|---|
| Recepción de eco HC-SR04 | 220 cm y 256 cm; 3/3 ecos válidos. | Confirmado en las capturas aportadas. |
| Apertura a 20 cm o menos | No aparece una lectura ≤20 cm en las capturas del 9 de diciembre. | Pendiente de prueba física. |
| Servo a 90° al abrir y 0° al cerrar | El firmware y la app reflejan esas posiciones. | Configurado en código; pendiente de verificar físicamente con este commit. |
| LED verde al abrir y rojo al cerrar | Firmware, diagnóstico y UI Android actualizados a esta asignación. | Configurado en código; pendiente de verificar físicamente con este commit. |
| LDR | Permanece en 1024 ADC en la captura reciente. | Lectura en extremo alto; pendiente de revisión eléctrica. |
| LCD opcional | Se observa en una fotografía, pero no es necesario para el alcance funcional solicitado. | No incorporado. |

Las capturas prueban que el sensor recibe ecos y que el diagnóstico nuevo está ejecutándose. No prueban todavía la apertura a ≤20 cm ni la nueva asignación física de LEDs y servo. Se requiere cargar el último firmware y realizar la prueba cercana/alejada para cerrar la validación.



## 10. Ajuste de presentación de la LDR en firmware directo

Se actualizó la lectura de la fotorresistencia en `firmware/WemosDirectFirebase/WemosDirectFirebase.ino`:
- Se toman ocho lecturas de A0 y se calcula el promedio para reducir fluctuaciones.
- Se conserva el valor ADC bruto en el campo `luzAdc` del JSON HTTP y de Firebase.
- El campo `luz` pasa a representar un nivel visual de brillo de 200 a 850, que es el número presentado por la app.
- Calibración inicial basada en las observaciones previas comunicadas: 400 ADC (sensor cubierto) -> 200; 1023 ADC (más iluminado) -> 850. Los valores intermedios aumentan de manera proporcional.
- En el Monitor Serie se muestran ambos datos: brillo normalizado y ADC bruto de A0.
- El diagnóstico de LED se presenta en el orden solicitado: barrera abierta = LED rojo APAGADO y LED verde ENCENDIDO; barrera cerrada = LED rojo ENCENDIDO y LED verde APAGADO.
- La aplicación deja de etiquetar el brillo normalizado como ADC y muestra el mismo campo `luz` recibido del WeMos.

**Límite de la calibración:** la conversión a 200 supone que el ADC bruto desciende aproximadamente a 400 al cubrir la LDR, según el ensayo previo comunicado. Si el ADC bruto permanece en 1023 tanto tapada como descubierta, el firmware no puede distinguir los dos niveles; será necesario revisar el divisor de tensión o la conexión A0. No se declara resuelta la lectura física hasta comparar ambos estados en Monitor Serie después de cargar esta versión.
