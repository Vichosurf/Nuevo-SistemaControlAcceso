/*
 * Sistema de Control de Acceso IoT
 * Prueba básica de la placa WeMos D1 mini (ESP8266).
 *
 * Objetivos:
 * 1. Verificar que Arduino IDE puede cargar el sketch por USB/serial.
 * 2. Verificar la salida del Monitor Serie a 115200 baudios.
 * 3. Verificar el LED integrado de la placa.
 *
 * Esta prueba NO usa Wi-Fi, Firebase, sensores ni servomotor.
 * Desconectar todos los componentes externos antes de cargar.
 */

#ifndef LED_BUILTIN
#define LED_BUILTIN 2  // GPIO2, usado por el LED integrado en muchas D1 mini
#endif

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(LED_BUILTIN, OUTPUT);

  // En la WeMos D1 mini, el LED integrado normalmente es activo en LOW.
  digitalWrite(LED_BUILTIN, HIGH);

  Serial.println();
  Serial.println("==================================");
  Serial.println("WEMOS D1 MINI - PRUEBA USB/SERIAL");
  Serial.println("Placa: LOLIN(WEMOS) D1 R2 & mini");
  Serial.println("Puerto esperado en este equipo: COM9");
  Serial.println("Prueba iniciada correctamente.");
  Serial.println("==================================");
}

void loop() {
  digitalWrite(LED_BUILTIN, LOW);
  Serial.println("[PRUEBA] LED integrado encendido");
  delay(500);

  digitalWrite(LED_BUILTIN, HIGH);
  Serial.println("[PRUEBA] LED integrado apagado");
  delay(500);
}
