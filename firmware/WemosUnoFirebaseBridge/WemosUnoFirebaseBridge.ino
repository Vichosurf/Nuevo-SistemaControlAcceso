/*
 * SistemaControlAcceso - Puente WeMos D1 mini / ESP8266 + Arduino Uno
 *
 * Arquitectura:
 * - Arduino Uno: lee HC-SR04/LDR y controla servo/LEDs.
 * - WeMos: conecta Wi-Fi, Firebase RTDB y comunica comandos/telemetria por UART.
 * - Android: escribe /comandos/ultimo y lee estado/confirmacion desde Firebase.
 *
 * UART:
 *   WeMos D5 (RX) <- divisor de tension desde Arduino D11 (TX 5 V)
 *   WeMos D6 (TX) -> Arduino D10 (RX)
 *   GND Arduino y WeMos comunes.
 *
 * Librerias Arduino IDE: ESP8266 Core, FirebaseClient (Mobizt).
 * No mezclar con el firmware directo WemosDirectFirebase.ino.
 */

#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <SoftwareSerial.h>
#include <FirebaseClient.h>
#include <bearssl/bearssl_hash.h>
#include "secrets.h"

const uint8_t PIN_UNO_RX = D5; // RX WeMos <- TX Arduino mediante divisor
const uint8_t PIN_UNO_TX = D6; // TX WeMos -> RX Arduino
SoftwareSerial unoSerial(PIN_UNO_RX, PIN_UNO_TX);

WiFiClientSecure sslClient;
using AsyncClient = AsyncClientClass;
AsyncClient firebaseClient(sslClient);

UserAuth userAuth(FIREBASE_API_KEY, DEVICE_EMAIL, DEVICE_PASSWORD, 3000);
FirebaseApp firebaseApp;
RealtimeDatabase database;

String uartLine;
bool firebaseIniciado = false;
bool secuenciaInicializada = false;
bool lecturaAckPendiente = false;
bool lecturaComandoPendiente = false;

unsigned long ultimaConsultaComando = 0;
unsigned long ultimaLecturaUart = 0;
unsigned long ultimoReintentoWifi = 0;

unsigned long long ultimaSecuenciaConfirmada = 0;
unsigned long long ultimaSecuenciaEnviada = 0;

const unsigned long INTERVALO_COMANDO = 600;
const unsigned long INTERVALO_REINTENTO_WIFI = 10000;

// --------------------------------------------------
// Helpers
// --------------------------------------------------

String numero64(unsigned long long value) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%llu", value);
  return String(buffer);
}

String sha256Hex(const String& entrada) {
  br_sha256_context contexto;
  br_sha256_init(&contexto);
  br_sha256_update(&contexto, entrada.c_str(), entrada.length());

  uint8_t digest[32];
  br_sha256_out(&contexto, digest);

  String resultado;
  for (uint8_t i = 0; i < 32; i++) {
    char parte[3];
    snprintf(parte, sizeof(parte), "%02x", digest[i]);
    resultado += parte;
  }
  return resultado;
}

String crearChecksum(unsigned long long seq,
                     const String& comando,
                     const String& payload,
                     unsigned long long timestamp) {
  const String base = numero64(seq) + "|" + comando + "|" +
                      payload + "|" + numero64(timestamp);

  // String::toUpperCase() modifica la variable y no devuelve un String.
  String checksum = sha256Hex(base).substring(0, 8);
  checksum.toUpperCase();
  return checksum;
}

String campoJsonString(const String& json, const String& key) {
  const String token = "\"" + key + "\"";
  int pos = json.indexOf(token);
  if (pos < 0) return "";

  int colon = json.indexOf(':', pos + token.length());
  if (colon < 0) return "";

  int start = json.indexOf('"', colon + 1);
  if (start < 0) return "";

  int end = json.indexOf('"', start + 1);
  if (end < 0) return "";

  return json.substring(start + 1, end);
}

String campoJsonNumero(const String& json, const String& key) {
  const String token = "\"" + key + "\"";
  int pos = json.indexOf(token);
  if (pos < 0) return "";

  int colon = json.indexOf(':', pos + token.length());
  if (colon < 0) return "";

  int start = colon + 1;
  while (start < (int)json.length() && json[start] == ' ') start++;

  int end = start;
  while (end < (int)json.length() &&
         (isDigit(json[end]) || json[end] == '-')) end++;

  if (end == start) return "";
  return json.substring(start, end);
}

String valorPayload(const String& payload,
                    const String& key,
                    const String& fallback) {
  const String token = key + "=";
  int start = payload.indexOf(token);
  if (start < 0) return fallback;

  start += token.length();
  int end = payload.indexOf(';', start);
  if (end < 0) end = payload.length();

  return payload.substring(start, end);
}

void procesarResultadoFirebase(AsyncResult& resultado);

// --------------------------------------------------
// UART Uno -> WeMos -> Firebase
// --------------------------------------------------

void publicarTelemetriaArduino(const String& line) {
  // S|telemetrySeq|distance|light|angle|mode|emergency|unoMillis|appliedCommandSeq
  long telemetrySeq = 0;
  int distance = 999;
  int light = 0;
  int angle = 0;
  int emergency = 0;
  char mode[12] = "AUTO";
  unsigned long unoMillis = 0;
  long appliedCommandSeq = 0;

  const int parsed = sscanf(
      line.c_str(),
      "S|%ld|%d|%d|%d|%11[^|]|%d|%lu|%ld",
      &telemetrySeq, &distance, &light, &angle,
      mode, &emergency, &unoMillis, &appliedCommandSeq);

  if (parsed != 8) {
    Serial.println("[UART] Trama de telemetria invalida.");
    return;
  }

  if (!firebaseApp.ready()) return;

  const bool open = angle >= 45;

  String sensors = "{";
  sensors += "\"distancia\":" + String(distance) + ",";
  sensors += "\"luz\":" + String(light) + ",";
  sensors += "\"anguloServo\":" + String(angle) + ",";
  sensors += "\"barrera\":\"" + String(open ? "abierta" : "cerrada") + "\",";
  sensors += "\"modo\":\"" + String(mode) + "\",";
  sensors += "\"emergencia\":";
  sensors += (emergency == 1 ? "true" : "false");
  sensors += ",";
  sensors += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  sensors += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  sensors += "\"secuenciaArduino\":" + String(telemetrySeq) + ",";
  sensors += "\"actualizadoEn\":" + String(millis());
  sensors += "}";

  database.set<object_t>(
      firebaseClient, "/sensores", object_t(sensors),
      procesarResultadoFirebase, "writeSensors");

  String access = "{";
  access += "\"barrera\":\"" + String(open ? "abierta" : "cerrada") + "\",";
  access += "\"barreraAbierta\":";
  access += (open ? "true" : "false");
  access += ",";
  access += "\"anguloServo\":" + String(angle) + ",";
  access += "\"modo\":\"" + String(mode) + "\",";
  access += "\"emergencia\":";
  access += (emergency == 1 ? "true" : "false");
  access += ",";
  access += "\"confirmadoArduino\":";
  access += (appliedCommandSeq >= 0 ? "true" : "false");
  access += ",";
  access += "\"secuenciaComandoConfirmada\":" + String(appliedCommandSeq) + ",";
  access += "\"secuenciaArduino\":" + String(telemetrySeq) + ",";
  access += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  access += "\"actualizadoEn\":" + String(millis());
  access += "}";

  database.set<object_t>(
      firebaseClient, "/acceso", object_t(access),
      procesarResultadoFirebase, "writeAccess");

  if (appliedCommandSeq > 0 &&
      (unsigned long long)appliedCommandSeq > ultimaSecuenciaConfirmada) {
    ultimaSecuenciaConfirmada = (unsigned long long)appliedCommandSeq;
    Serial.print("[UNO] Comando aplicado y confirmado: ");
    Serial.println(numero64(ultimaSecuenciaConfirmada));
  }
}

void leerUART() {
  while (unoSerial.available()) {
    const char c = (char)unoSerial.read();

    if (c == '\n') {
      uartLine.trim();
      if (uartLine.startsWith("S|")) {
        publicarTelemetriaArduino(uartLine);
      }
      uartLine = "";
    } else if (c != '\r' && uartLine.length() < 110) {
      uartLine += c;
    } else if (uartLine.length() >= 110) {
      uartLine = "";
      Serial.println("[UART] Trama excede el limite; descartada.");
    }
  }
}

// --------------------------------------------------
// Firebase RTDB -> WeMos -> UART Arduino
// --------------------------------------------------

void enviarComandoAlArduino(unsigned long long seq,
                            const String& command,
                            const String& payload) {
  String mode = "AUTO";
  String distance = "20";
  String light = "400";
  String emergency = "0";

  if (command == "ABRIR") {
    mode = "OPEN";
  } else if (command == "CERRAR") {
    mode = "CLOSED";
  } else if (command == "SET_CONFIG") {
    mode = valorPayload(payload, "mode", "AUTO");
    distance = valorPayload(payload, "distanceThreshold", "20");
    light = valorPayload(payload, "lightThreshold", "400");
    emergency = valorPayload(payload, "emergency", "0");
  } else {
    Serial.println("[Firebase] Comando no soportado.");
    return;
  }

  if (mode != "AUTO" && mode != "OPEN" && mode != "CLOSED") {
    Serial.println("[Firebase] Modo rechazado.");
    return;
  }

  String uartCommand = "C|" + numero64(seq) + "|SET_CONFIG|" +
      mode + "|" + distance + "|" + light + "|" + emergency;

  unoSerial.println(uartCommand);
  ultimaSecuenciaEnviada = seq;

  Serial.print("[UART] Enviado al Arduino: ");
  Serial.println(uartCommand);
}

void procesarComandoJson(const String& json) {
  String seqText = campoJsonNumero(json, "seq");
  String timestampText = campoJsonNumero(json, "timestamp");
  String command = campoJsonString(json, "comando");
  String payload = campoJsonString(json, "payload");
  String checksum = campoJsonString(json, "checksum");

  if (seqText.length() == 0 || timestampText.length() == 0 ||
      command.length() == 0 || checksum.length() == 0) {
    return;
  }

  const unsigned long long seq = strtoull(seqText.c_str(), NULL, 10);
  const unsigned long long timestamp = strtoull(timestampText.c_str(), NULL, 10);

  if (seq <= ultimaSecuenciaConfirmada) return;

  const String expected = crearChecksum(seq, command, payload, timestamp);
  if (!checksum.equalsIgnoreCase(expected)) {
    Serial.println("[Firebase] Comando rechazado: checksum no coincide.");
    return;
  }

  // Se repite hasta recibir la confirmacion del Arduino. El Uno descarta
  // secuencias ya aplicadas, evitando repetir acciones fisicas.
  enviarComandoAlArduino(seq, command, payload);
}

void solicitarSecuenciaInicial() {
  if (!firebaseApp.ready() || lecturaAckPendiente || secuenciaInicializada) return;

  lecturaAckPendiente = true;
  database.get(
      firebaseClient,
      "/acceso/secuenciaComandoConfirmada",
      procesarResultadoFirebase,
      false,
      "initialAck");
}

void consultarComandoFirebase() {
  if (!firebaseApp.ready() || !secuenciaInicializada || lecturaComandoPendiente) return;

  lecturaComandoPendiente = true;
  database.get(
      firebaseClient,
      "/comandos/ultimo",
      procesarResultadoFirebase,
      false,
      "readCommand");
}

void procesarResultadoFirebase(AsyncResult& resultado) {
  if (!resultado.isResult()) return;

  const String task = resultado.uid();

  if (resultado.isError()) {
    Firebase.printf("[Firebase] Error %s: %s\n",
        task.c_str(), resultado.error().message().c_str());

    if (task == "initialAck") {
      lecturaAckPendiente = false;
      ultimaSecuenciaConfirmada = 0;
      secuenciaInicializada = true;
    }
    if (task == "readCommand") lecturaComandoPendiente = false;
    return;
  }

  if (resultado.isEvent()) {
    Firebase.printf("[Firebase] Evento %s: %s\n",
        task.c_str(), resultado.eventLog().message().c_str());
  }

  if (resultado.available()) {
    String response = resultado.c_str();

    if (task == "initialAck") {
      response.trim();
      if (response == "null" || response.length() == 0) {
        ultimaSecuenciaConfirmada = 0;
      } else {
        ultimaSecuenciaConfirmada = strtoull(response.c_str(), NULL, 10);
      }
      lecturaAckPendiente = false;
      secuenciaInicializada = true;

      Serial.print("[Firebase] Ultima secuencia confirmada: ");
      Serial.println(numero64(ultimaSecuenciaConfirmada));
    } else if (task == "readCommand") {
      lecturaComandoPendiente = false;
      procesarComandoJson(response);
    }
  }
}

// --------------------------------------------------
// Wi-Fi y Firebase
// --------------------------------------------------

void iniciarFirebase() {
  if (firebaseIniciado || WiFi.status() != WL_CONNECTED) return;

  if (String(FIREBASE_API_KEY).length() == 0 ||
      String(FIREBASE_DATABASE_URL).indexOf("TU_DATABASE_URL") >= 0 ||
      String(DEVICE_EMAIL).indexOf("example.com") >= 0 ||
      String(DEVICE_PASSWORD).length() < 8) {
    Serial.println("[Firebase] Completa secrets.h para habilitar RTDB.");
    return;
  }

  // Ajuste para laboratorio: omite validacion del certificado TLS.
  // Para un despliegue real se debe validar el certificado del servidor.
  sslClient.setInsecure();
  sslClient.setBufferSizes(4096, 1024);

  initializeApp(
      firebaseClient, firebaseApp,
      getAuth(userAuth), procesarResultadoFirebase, "authTask");

  firebaseApp.getApp<RealtimeDatabase>(database);
  database.url(FIREBASE_DATABASE_URL);

  firebaseIniciado = true;
  Serial.println("[Firebase] Cliente RTDB inicializado.");
}

void iniciarWiFi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("[WiFi] Conectando al router");
  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - start < 20000) {
    delay(300);
    Serial.print(".");
    yield();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.print("[WiFi] IP WeMos: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println();
    Serial.println("[WiFi] Sin conexion todavia; se reintentara.");
  }
}

// --------------------------------------------------
// Setup / Loop
// --------------------------------------------------

void setup() {
  Serial.begin(115200);
  unoSerial.begin(9600);
  uartLine.reserve(120);

  Serial.println();
  Serial.println("SistemaControlAcceso - Puente WeMos / Arduino Uno");
  Serial.println("UART 9600 baudios: D5 RX, D6 TX");

  iniciarWiFi();
  if (WiFi.status() == WL_CONNECTED) iniciarFirebase();
}

void loop() {
  leerUART();

  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - ultimoReintentoWifi >= INTERVALO_REINTENTO_WIFI) {
      ultimoReintentoWifi = millis();
      WiFi.reconnect();
    }
  } else if (!firebaseIniciado) {
    iniciarFirebase();
  }

  if (firebaseIniciado) {
    firebaseApp.loop();

    if (firebaseApp.ready()) {
      if (!secuenciaInicializada) solicitarSecuenciaInicial();

      if (secuenciaInicializada &&
          millis() - ultimaConsultaComando >= INTERVALO_COMANDO) {
        ultimaConsultaComando = millis();
        consultarComandoFirebase();
      }
    }
  }

  yield();
}
