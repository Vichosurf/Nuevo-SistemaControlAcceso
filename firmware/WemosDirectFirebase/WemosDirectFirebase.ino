/*
 * SistemaControlAcceso - WeMos D1 / ESP8266 (sensores y actuadores directos)
 * HTTP local Android + Firebase Realtime Database.
 * El AP local permanece disponible aunque falle Internet/Firebase.
 *
 * Copia secrets.example.h como secrets.h y completa los datos locales.
 * Librerias: ESP8266 Core, Firebase ESP Client (Mobizt), Servo.
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>
#include <Firebase_ESP_Client.h>
#include <Hash.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"
#include "secrets.h"

const char* AP_SSID = "SistemaControlAcceso";
const char* AP_PASSWORD = "12345678";

const uint8_t PIN_SERVO = D5;
const uint8_t PIN_LED_VERDE = D6;
const uint8_t PIN_LED_ROJO = D7;
const uint8_t PIN_TRIG = D1;
const uint8_t PIN_ECHO = D2;
const uint8_t PIN_LDR = A0;

ESP8266WebServer server(80);
Servo servoBarrera;
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

String estadoBarrera = "cerrada";
String modoSistema = "manual";
String motivoEstado = "inicio";
long distanciaCm = 999;
int lecturaLuz = 0;
long long ultimaSecuenciaConfirmada = 0;

unsigned long ultimoSensorMs = 0;
unsigned long ultimaPublicacionMs = 0;
unsigned long ultimoComandoMs = 0;
unsigned long ultimoReintentoWifiMs = 0;
bool firebaseConfigurado = false;
bool staConectadoAnterior = false;
bool secuenciaInicializada = false;

const unsigned long INTERVALO_SENSORES = 250;
const unsigned long INTERVALO_FIREBASE = 2000;
const unsigned long INTERVALO_COMANDO = 600;
const unsigned long INTERVALO_REINTENTO_WIFI = 10000;

String uint64Texto(unsigned long long valor) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%llu", valor);
  return String(buffer);
}

String checksumComando(long long seq, const String& comando,
                       const String& payload, unsigned long long timestamp) {
  String base = uint64Texto((unsigned long long)seq) + "|" + comando + "|" +
                payload + "|" + uint64Texto(timestamp);
  String digest = sha256(base);
  return digest.substring(0, 8).toUpperCase();
}

long medirDistanciaCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, 25000);
  if (duracion == 0) return 999;
  return (long)(duracion * 0.034 / 2.0);
}

void actualizarSensores() {
  distanciaCm = medirDistanciaCm();
  lecturaLuz = analogRead(PIN_LDR);
}

void abrirBarrera(const String& motivo) {
  estadoBarrera = "abierta";
  motivoEstado = motivo;
  servoBarrera.write(90);
  digitalWrite(PIN_LED_ROJO, HIGH);
  digitalWrite(PIN_LED_VERDE, LOW);
  Serial.println("[ACTUADOR] Barrera ABIERTA");
}

void cerrarBarrera(const String& motivo) {
  estadoBarrera = "cerrada";
  motivoEstado = motivo;
  servoBarrera.write(0);
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_LED_VERDE, HIGH);
  Serial.println("[ACTUADOR] Barrera CERRADA");
}

String crearJsonEstado() {
  String ip = (WiFi.status() == WL_CONNECTED)
      ? WiFi.localIP().toString()
      : WiFi.softAPIP().toString();

  String json = "{";
  json += "\"status\":\"ok\",";
  json += "\"conectado\":true,";
  json += "\"ip\":\"" + ip + "\",";
  json += "\"barrera\":\"" + estadoBarrera + "\",";
  json += "\"abierta\":";
  json += (estadoBarrera == "abierta" ? "true" : "false");
  json += ",";
  json += "\"modo\":\"" + modoSistema + "\",";
  json += "\"motivo\":\"" + motivoEstado + "\",";
  json += "\"distancia\":" + String(distanciaCm) + ",";
  json += "\"luz\":" + String(lecturaLuz) + ",";
  json += "\"totalEventos\":0,";
  json += "\"secuenciaComandoConfirmada\":" + uint64Texto((unsigned long long)ultimaSecuenciaConfirmada);
  json += "}";
  return json;
}

void responderEstado() {
  actualizarSensores();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", crearJsonEstado());
}

void handleAbrir() {
  abrirBarrera("comando_http_android");
  responderEstado();
}

void handleCerrar() {
  cerrarBarrera("comando_http_android");
  responderEstado();
}

void configurarHttp() {
  server.on("/", HTTP_GET, responderEstado);
  server.on("/estado", HTTP_GET, responderEstado);
  server.on("/status", HTTP_GET, responderEstado);
  server.on("/abrir", HTTP_GET, handleAbrir);
  server.on("/cerrar", HTTP_GET, handleCerrar);
  server.onNotFound([]() {
    server.send(404, "application/json",
                "{\"status\":\"error\",\"mensaje\":\"Ruta no encontrada\"}");
  });
  server.begin();
  Serial.println("[HTTP] Servidor iniciado en puerto 80");
}

void iniciarWiFi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);

  bool apOk = WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.println(apOk ? "[AP] Red local iniciada" : "[AP] Error al iniciar red local");
  Serial.print("[AP] SSID: ");
  Serial.println(AP_SSID);
  Serial.print("[AP] IP: ");
  Serial.println(WiFi.softAPIP());

  if (String(WIFI_SSID).length() > 0 &&
      String(WIFI_SSID) != "NOMBRE_ROUTER_2_4GHZ") {
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("[STA] Conectando al router");
  } else {
    Serial.println("[STA] Sin router configurado; Firebase queda pendiente.");
  }
}

void iniciarFirebase() {
  if (String(FIREBASE_API_KEY).length() == 0 ||
      String(FIREBASE_DATABASE_URL).indexOf("TU_DATABASE_URL") >= 0 ||
      String(DEVICE_EMAIL).indexOf("example.com") >= 0 ||
      String(DEVICE_PASSWORD).length() < 8) {
    Serial.println("[Firebase] Completa secrets.h para habilitar RTDB.");
    return;
  }

  config.api_key = FIREBASE_API_KEY;
  config.database_url = FIREBASE_DATABASE_URL;
  auth.user.email = DEVICE_EMAIL;
  auth.user.password = DEVICE_PASSWORD;
  config.token_status_callback = tokenStatusCallback;

  Firebase.reconnectWiFi(true);
  Firebase.begin(&config, &auth);
  firebaseConfigurado = true;
  Serial.println("[Firebase] Cliente RTDB configurado.");
}

void cargarUltimaSecuenciaConfirmada() {
  if (!Firebase.ready()) return;

  if (Firebase.RTDB.getJSON(&fbdo, "/acceso")) {
    FirebaseJson* json = fbdo.to<FirebaseJson*>();
    if (json) {
      FirebaseJsonData valor;
      json->get(valor, "secuenciaComandoConfirmada");
      if (valor.success) {
        ultimaSecuenciaConfirmada = (long long)valor.doubleValue;
      }
    }
  }
  secuenciaInicializada = true;
}

void publicarTelemetria() {
  if (!Firebase.ready()) return;

  FirebaseJson sensores;
  sensores.set("distancia", distanciaCm);
  sensores.set("luz", lecturaLuz);
  sensores.set("barrera", estadoBarrera);
  sensores.set("modo", modoSistema);
  sensores.set("rssi", WiFi.RSSI());
  sensores.set("ip", WiFi.localIP().toString());
  sensores.set("actualizadoEn", (long long)millis());

  if (!Firebase.RTDB.setJSON(&fbdo, "/sensores", &sensores)) {
    Serial.printf("[Firebase] Error /sensores: %s\n",
                  fbdo.errorReason().c_str());
    return;
  }

  FirebaseJson acceso;
  acceso.set("barrera", estadoBarrera);
  acceso.set("barreraAbierta", estadoBarrera == "abierta");
  acceso.set("anguloServo", estadoBarrera == "abierta" ? 90 : 0);
  acceso.set("modo", modoSistema);
  acceso.set("motivo", motivoEstado);
  acceso.set("ip", WiFi.localIP().toString());
  acceso.set("secuenciaComandoConfirmada",
             (double)ultimaSecuenciaConfirmada);
  acceso.set("actualizadoEn", (long long)millis());

  if (!Firebase.RTDB.setJSON(&fbdo, "/acceso", &acceso)) {
    Serial.printf("[Firebase] Error /acceso: %s\n",
                  fbdo.errorReason().c_str());
  }
}

void procesarComandoFirebase() {
  if (!Firebase.ready() || !secuenciaInicializada) return;

  if (!Firebase.RTDB.getJSON(&fbdo, "/comandos/ultimo")) return;

  FirebaseJson* json = fbdo.to<FirebaseJson*>();
  if (!json) return;

  FirebaseJsonData valor;
  json->get(valor, "seq");
  if (!valor.success) return;
  long long seq = (long long)valor.doubleValue;
  if (seq <= ultimaSecuenciaConfirmada) return;

  json->get(valor, "comando");
  String comando = valor.stringValue;
  json->get(valor, "payload");
  String payload = valor.stringValue;
  json->get(valor, "timestamp");
  unsigned long long timestamp = (unsigned long long)valor.doubleValue;
  json->get(valor, "checksum");
  String checksumRecibido = valor.stringValue;

  String checksumEsperado = checksumComando(seq, comando, payload, timestamp);
  if (checksumRecibido != checksumEsperado) {
    Serial.println("[Firebase] Comando rechazado: checksum no coincide.");
    return;
  }

  if (comando == "ABRIR") {
    abrirBarrera("comando_firebase_android");
  } else if (comando == "CERRAR") {
    cerrarBarrera("comando_firebase_android");
  } else {
    Serial.println("[Firebase] Comando no soportado.");
    return;
  }

  ultimaSecuenciaConfirmada = seq;
  publicarTelemetria();
  Serial.print("[Firebase] Comando confirmado: ");
  Serial.println(uint64Texto((unsigned long long)seq));
}

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);

  servoBarrera.attach(PIN_SERVO);
  cerrarBarrera("inicio");

  iniciarWiFi();
  configurarHttp();
  iniciarFirebase();

  Serial.println("======================================");
  Serial.println("WeMos listo para Android");
  Serial.println("HTTP local: http://192.168.4.1/estado");
  Serial.println("======================================");
}

void loop() {
  server.handleClient();
  unsigned long ahora = millis();

  if (ahora - ultimoSensorMs >= INTERVALO_SENSORES) {
    ultimoSensorMs = ahora;
    actualizarSensores();
  }

  bool staConectado = WiFi.status() == WL_CONNECTED;
  if (staConectado && !staConectadoAnterior) {
    Serial.print("[STA] Router conectado. IP del WeMos: ");
    Serial.println(WiFi.localIP());
  }
  if (!staConectado && staConectadoAnterior) {
    Serial.println("[STA] Router desconectado. AP local sigue disponible.");
  }
  staConectadoAnterior = staConectado;

  if (!staConectado && String(WIFI_SSID).length() > 0 &&
      String(WIFI_SSID) != "NOMBRE_ROUTER_2_4GHZ" &&
      ahora - ultimoReintentoWifiMs >= INTERVALO_REINTENTO_WIFI) {
    ultimoReintentoWifiMs = ahora;
    WiFi.reconnect();
  }

  if (firebaseConfigurado && Firebase.ready()) {
    if (!secuenciaInicializada) {
      cargarUltimaSecuenciaConfirmada();
    }

    if (ahora - ultimoComandoMs >= INTERVALO_COMANDO) {
      ultimoComandoMs = ahora;
      procesarComandoFirebase();
    }

    if (ahora - ultimaPublicacionMs >= INTERVALO_FIREBASE) {
      ultimaPublicacionMs = ahora;
      publicarTelemetria();
    }
  }

  yield();
}
