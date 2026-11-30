# Pruebas de hardware – WeMos D1 mini

Esta carpeta contiene pruebas aisladas del firmware de integración. No reemplaza ni modifica `firmware/WemosDirectFirebase/`.

## Prueba inicial: comunicación USB y carga

1. Desconectar de la WeMos todos los módulos externos (servo, HC-SR04, LDR externo y LEDs).
2. Conectar la WeMos D1 mini directamente al computador mediante un cable USB de datos.
3. En Arduino IDE seleccionar:
   - Placa: `LOLIN(WEMOS) D1 R2 & mini`
   - Puerto: el COM que corresponda a la placa (en el equipo de prueba se espera COM9; puede cambiar).
   - Upload Speed: comenzar con 115200.
4. Abrir `Prueba_WeMos_D1_Mini.ino`, verificar y subir.
5. Si la carga termina, abrir Monitor Serie a 115200 baudios y comprobar los mensajes de inicio. El LED integrado debe parpadear aproximadamente cada 500 ms.
6. Registrar fecha, placa, puerto, velocidad de carga, resultado y texto exacto de cualquier error.

## Si aparece “Timed out waiting for packet header”

- Cerrar Monitor Serie y cualquier programa que pueda ocupar el puerto.
- Confirmar que COM9 siga siendo el puerto de la placa.
- Probar otro cable USB de datos y otro puerto USB directo del computador.
- Confirmar que el paquete ESP8266 esté instalado y que la placa seleccionada sea la correcta.
- Probar Upload Speed 57600.
- Si la placa no entra automáticamente al bootloader, se puede forzar GPIO0: con la placa sin alimentación, conectar D3 (GPIO0) a GND, conectar USB y pulsar/sueltar RESET durante el intento de carga. Retirar el puente solo con la placa desconectada, después de la carga. No conectar D3 a 3.3 V ni a 5 V.

## Seguridad eléctrica

No realizar la prueba con el circuito conectado. Antes de volver a conectar el HC-SR04, adaptar ECHO a 3.3 V. Alimentar el servo con una fuente adecuada y compartir GND con la WeMos. Verificar el rango permitido de A0 para la variante exacta de la placa.

## Importante

Esta prueba solo valida carga USB y funcionamiento básico del LED integrado. No valida Wi-Fi, Firebase, sensores, servomotor ni comunicación Android–WeMos. Para la integración posterior se utilizará el firmware existente en `firmware/WemosDirectFirebase/`.
