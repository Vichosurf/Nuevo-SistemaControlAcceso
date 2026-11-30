/*
 * SistemaControlAcceso
 * Prueba aislada de carga USB para WeMos D1 mini (ESP8266).
 *
 * Esta prueba NO usa Wi-Fi, Firebase, sensores ni servo.
 * Desconectar todo el hardware externo antes de cargar.
 */

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH); // LED integrado apagado (activo en LOW)

  Serial.println();
  Serial.println("WEMOS D1 MINI");
  Serial.println("PRUEBA DE COMUNICACION USB");
  Serial.println("Si este programa se cargo, el bootloader y la carga funcionan.");
}

void loop() {
  digitalWrite(LED_BUILTIN, LOW);  // LED integrado encendido
  delay(500);

  digitalWrite(LED_BUILTIN, HIGH); // LED integrado apagado
  delay(500);
}
