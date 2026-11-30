# Pruebas de hardware - WeMos D1 mini

Esta carpeta contiene pruebas aisladas para diagnosticar la placa ESP8266 antes de cargar el firmware de integración con Android y Firebase.

## Estructura

```text
pruebas/
├── README.md
└── Prueba_WeMos_D1_Mini/
    └── Prueba_WeMos_D1_Mini.ino
```

## Prueba inicial: comunicación USB y LED integrado

Archivo: `Prueba_WeMos_D1_Mini/Prueba_WeMos_D1_Mini.ino`

1. Desconecta de la WeMos el servo, HC-SR04, LDR, LED externos y todos los cables de la protoboard.
2. Conecta la WeMos D1 mini al computador mediante un cable USB con datos.
3. En Arduino IDE selecciona:
   - Placa: `LOLIN(WEMOS) D1 R2 & mini`
   - Puerto: el COM asignado por Windows (en la estación actual se informó COM9; puede cambiar).
   - Upload Speed: `115200`.
   - CPU Frequency: `80 MHz`.
   - Flash Size: `4MB` (la opción exacta puede variar según la versión del core).
4. Abre el archivo `.ino` como sketch independiente, pulsa Verificar y después Subir.
5. Cuando la carga termine, abre el Monitor Serie a `115200 baudios`. Deben aparecer los dos mensajes de prueba.
6. El LED integrado debe parpadear aproximadamente cada medio segundo.

## Qué demuestra y qué no demuestra

- Una carga exitosa demuestra que Arduino IDE pudo comunicarse con el cargador serial y escribir el sketch en la placa.
- Los mensajes de inicio demuestran que el ESP8266 ejecutó el programa y que el Monitor Serie recibe datos.
- El parpadeo demuestra que el firmware de prueba está ejecutándose y controla el LED integrado.
- Esta prueba NO demuestra conexión Wi-Fi, funcionamiento de sensores, servo, Firebase ni comunicación con Android.

## Si aparece "Failed to connect to ESP8266"

- Confirma que el puerto seleccionado sea el COM que aparece al conectar la placa.
- Cierra el Monitor Serie y cualquier aplicación que tenga ocupado el puerto.
- Prueba un cable USB de datos y otro puerto USB directo del computador.
- Desconecta cualquier circuito de los pines del ESP8266 durante la carga.
- Si el modelo no dispone de botón FLASH, GPIO0 (D3) debe estar en LOW durante el reinicio para entrar en modo de carga. Solo realiza el procedimiento manual con la placa desconectada y un puente temporal D3-GND; retíralo al terminar. No conectes D3 a 3,3 V ni 5 V.

## Siguiente etapa

Cuando esta prueba se cargue y ejecute correctamente, continuar con el firmware de integración:

`firmware/WemosDirectFirebase/WemosDirectFirebase.ino`

No reemplazar ni pegar el sketch de prueba dentro del firmware principal. Mantener ambos como archivos independientes.
