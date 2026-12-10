/*
 * SistemaControlAcceso - WeMos D1 / ESP8266 directo
 * HTTP local para Android + Firebase Realtime Database cuando hay Internet.
 *
 * Hardware directo al WeMos:
 * Servo D5, LED verde D6, LED rojo D7, HC-SR04 TRIG D1/ECHO D2, LDR A0.
 *
 * Librerias: FirebaseClient (Mobizt), Servo, ESP8266 Core.
 * Copiar secrets.example.h como secrets.h y completar credenciales locales.
 */

#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <ESP8266WebServer.h>
#include <Servo.h>
#include <FirebaseClient.h>
#include <bearssl/bearssl_hash.h>
#include <time.h>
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

WiFiClientSecure sslClient;
using AsyncClient = AsyncClientClass;
AsyncClient firebaseClient(sslClient);

UserAuth userAuth(FIREBASE_API_KEY, DEVICE_EMAIL, DEVICE_PASSWORD, 3000);
FirebaseApp firebaseApp;
RealtimeDatabase database;

String estadoBarrera = "cerrada";
String modoSistema = "automatico";
String motivoEstado = "inicio";
bool modoManual = false;
long distanciaCm = 999;
int lecturaLuz = 200;       // Nivel de brillo normalizado para Android (200..850).
int lecturaLuzAdc = 0;      // Lectura ADC bruta de A0 para diagnostico.
// Diagnostico del HC-SR04: duracion de cada pulso ECHO (0 = sin eco recibido).
unsigned long duracionesEcoUs[3] = {0, 0, 0};
uint8_t ecosValidosUltimaMedicion = 0;
unsigned long ultimaDeteccion = 0;
unsigned long ultimoDiagnostico = 0;

unsigned long ultimaLecturaSensores = 0;
unsigned long ultimaPublicacion = 0;
unsigned long ultimaConsultaComando = 0;
unsigned long ultimoReintentoWifi = 0;

unsigned long long ultimaSecuenciaConfirmada = 0;

bool firebaseIniciado = false;
bool staConectadoAnterior = false;
bool lecturaInicialConfirmacionPendiente = false;
bool secuenciaInicializada = false;
bool lecturaComandoPendiente = false;

const unsigned long INTERVALO_SENSORES = 250;
const unsigned long INTERVALO_FIREBASE = 2000;
const unsigned long INTERVALO_COMANDO = 700;
const unsigned long INTERVALO_REINTENTO_WIFI = 10000;
const int UMBRAL_DISTANCIA_CM = 20;
// Calibracion LDR basada en las lecturas reportadas en el montaje:
// cubierta ~= 400 ADC -> brillo 200; iluminada ~= 1023 ADC -> brillo 850.
const int LDR_ADC_OSCURO = 400;
const int LDR_ADC_CLARO = 1023;
const int LDR_BRILLO_MINIMO = 200;
const int LDR_BRILLO_MAXIMO = 850;
// Posiciones distintas para que el servo pueda abrir y cerrar la barrera.
const uint8_t ANGULO_SERVO_ABIERTO = 90;
const uint8_t ANGULO_SERVO_CERRADO = 0;
const unsigned long ESPERA_CIERRE_MS = 3000;

String numero64(unsigned long long valor) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%llu", valor);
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
  String base = numero64(seq) + "|" + comando + "|" +
                payload + "|" + numero64(timestamp);

  // En ESP8266, String::toUpperCase() modifica el objeto y devuelve void.
  String checksum = sha256Hex(base).substring(0, 8);
  checksum.toUpperCase();
  return checksum;
}

String campoJsonString(const String& json, const String& clave) {
  String token = "\"" + clave + "\"";
  int posicion = json.indexOf(token);
  if (posicion < 0) return "";

  int dosPuntos = json.indexOf(':', posicion + token.length());
  if (dosPuntos < 0) return "";

  int inicio = json.indexOf('"', dosPuntos + 1);
  if (inicio < 0) return "";

  int fin = json.indexOf('"', inicio + 1);
  if (fin < 0) return "";

  return json.substring(inicio + 1, fin);
}

String campoJsonNumero(const String& json, const String& clave) {
  String token = "\"" + clave + "\"";
  int posicion = json.indexOf(token);
  if (posicion < 0) return "";

  int dosPuntos = json.indexOf(':', posicion + token.length());
  if (dosPuntos < 0) return "";

  int inicio = dosPuntos + 1;
  while (inicio < (int)json.length() &&
         (json[inicio] == ' ' || json[inicio] == '\t')) inicio++;

  int fin = inicio;
  while (fin < (int)json.length() &&
         (isDigit(json[fin]) || json[fin] == '-')) {
    fin++;
  }

  if (fin == inicio) return "";
  return json.substring(inicio, fin);
}

long medirDistanciaCm() {
  // El HC-SR04 puede perder alguna lectura aislada. Se realizan tres
  // intentos y se utilizan solo los ecos validos para reducir falsos 999.
  long lecturasValidas[3];
  uint8_t cantidadValidas = 0;
  ecosValidosUltimaMedicion = 0;

  for (uint8_t intento = 0; intento < 3; intento++) {
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(3);
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_TRIG, LOW);

    // 30000 us cubren aproximadamente hasta 5 metros.
    unsigned long duracion = pulseIn(PIN_ECHO, HIGH, 30000UL);
    duracionesEcoUs[intento] = duracion;

    if (duracion > 0) {
      long distancia = (long)(duracion * 0.0343 / 2.0);

      // Rango util habitual del HC-SR04: aproximadamente 2 a 400 cm.
      if (distancia >= 2 && distancia <= 400) {
        lecturasValidas[cantidadValidas++] = distancia;
        ecosValidosUltimaMedicion++;
      }
    }

    // Separacion entre disparos para evitar ecos residuales.
    if (intento < 2) delay(30);
  }

  if (cantidadValidas == 0) return 999;
  if (cantidadValidas == 1) return lecturasValidas[0];

  if (cantidadValidas == 2) {
    return (lecturasValidas[0] + lecturasValidas[1]) / 2;
  }

  // Mediana de tres lecturas: reduce valores aislados incorrectos.
  if (lecturasValidas[0] > lecturasValidas[1]) {
    long temporal = lecturasValidas[0];
    lecturasValidas[0] = lecturasValidas[1];
    lecturasValidas[1] = temporal;
  }
  if (lecturasValidas[1] > lecturasValidas[2]) {
    long temporal = lecturasValidas[1];
    lecturasValidas[1] = lecturasValidas[2];
    lecturasValidas[2] = temporal;
  }
  if (lecturasValidas[0] > lecturasValidas[1]) {
    long temporal = lecturasValidas[0];
    lecturasValidas[0] = lecturasValidas[1];
    lecturasValidas[1] = temporal;
  }

  return lecturasValidas[1];
}

int leerLdrAdcPromedio() {
  // Promedia varias muestras para reducir fluctuaciones electricas en A0.
  unsigned long suma = 0;
  const uint8_t muestras = 8;

  for (uint8_t i = 0; i < muestras; i++) {
    suma += analogRead(PIN_LDR);
    delay(2);
  }

  // En ESP8266 la lectura ADC nominal es 0..1023; proteger el rango.
  return constrain((int)(suma / muestras), 0, 1023);
}

int convertirLdrABrillo(int adc) {
  // En las pruebas comunicadas: tapado ~400 y descubierto cercano al maximo.
  // Se transforma ese rango al indicador visual 200..850 para la app.
  adc = constrain(adc, LDR_ADC_OSCURO, LDR_ADC_CLARO);
  long brillo = map(adc, LDR_ADC_OSCURO, LDR_ADC_CLARO,
                    LDR_BRILLO_MINIMO, LDR_BRILLO_MAXIMO);
  return constrain((int)brillo, LDR_BRILLO_MINIMO, LDR_BRILLO_MAXIMO);
}

void actualizarSensores() {
  distanciaCm = medirDistanciaCm();
  lecturaLuzAdc = leerLdrAdcPromedio();
  lecturaLuz = convertirLdrABrillo(lecturaLuzAdc);
}

void abrirBarrera(const String& motivo) {
  bool cambio = (estadoBarrera != "abierta");
  estadoBarrera = "abierta";
  motivoEstado = motivo;

  servoBarrera.write(ANGULO_SERVO_ABIERTO);
  // Comportamiento solicitado: barrera abierta = LED verde encendido.
  digitalWrite(PIN_LED_VERDE, HIGH);
  digitalWrite(PIN_LED_ROJO, LOW);

  if (cambio) {
    Serial.print("[ACTUADOR] Barrera ABIERTA -> ");
    Serial.println(motivo);
  }
}

void cerrarBarrera(const String& motivo) {
  bool cambio = (estadoBarrera != "cerrada");
  estadoBarrera = "cerrada";
  motivoEstado = motivo;

  servoBarrera.write(ANGULO_SERVO_CERRADO);
  // Comportamiento solicitado: barrera cerrada = LED rojo encendido.
  digitalWrite(PIN_LED_ROJO, HIGH);
  digitalWrite(PIN_LED_VERDE, LOW);

  if (cambio) {
    Serial.print("[ACTUADOR] Barrera CERRADA -> ");
    Serial.println(motivo);
  }
}

void evaluarModoAutomatico(unsigned long ahora) {
  if (modoManual) return;

  // La apertura automatica depende de proximidad. La LDR se conserva
  // como telemetria ambiental y no autoriza por si sola una apertura.
  bool objetoCercano = (distanciaCm > 0 && distanciaCm <= UMBRAL_DISTANCIA_CM);

  if (objetoCercano) {
    ultimaDeteccion = ahora;
    abrirBarrera("objeto_cercano");
  } else if (estadoBarrera == "abierta" &&
             ahora - ultimaDeteccion >= ESPERA_CIERRE_MS) {
    cerrarBarrera("objeto_alejado");
  }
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
  json += "\"luzAdc\":" + String(lecturaLuzAdc) + ",";
  json += "\"umbralDistancia\":" + String(UMBRAL_DISTANCIA_CM) + ",";
  json += "\"esperaCierreMs\":" + String(ESPERA_CIERRE_MS) + ",";
  json += "\"totalEventos\":0,";
  json += "\"secuenciaComandoConfirmada\":" + numero64(ultimaSecuenciaConfirmada);
  json += "}";
  return json;
}

void responderEstado() {
  actualizarSensores();
  evaluarModoAutomatico(millis());
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", crearJsonEstado());
}

void handleAbrir() {
  modoManual = true;
  modoSistema = "manual_abierta";
  abrirBarrera("comando_http_android");
  responderEstado();
}

void handleCerrar() {
  modoManual = true;
  modoSistema = "manual_cerrada";
  cerrarBarrera("comando_http_android");
  responderEstado();
}

void handleAuto() {
  modoManual = false;
  modoSistema = "automatico";
  ultimaDeteccion = millis();
  actualizarSensores();
  evaluarModoAutomatico(millis());
  responderEstado();
}

void configurarServidorHttp() {
  server.on("/", HTTP_GET, responderEstado);
  server.on("/estado", HTTP_GET, responderEstado);
  server.on("/status", HTTP_GET, responderEstado);
  server.on("/abrir", HTTP_GET, handleAbrir);
  server.on("/cerrar", HTTP_GET, handleCerrar);
  server.on("/auto", HTTP_GET, handleAuto);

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
  // Firebase requiere hora de red para publicar latidos verificables.
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");

  bool apOk = WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println(apOk
      ? "[AP] Red local SistemaControlAcceso iniciada"
      : "[AP] Error iniciando punto de acceso");

  Serial.print("[AP] IP local: ");
  Serial.println(WiFi.softAPIP());

  if (String(WIFI_SSID).length() > 0 &&
      String(WIFI_SSID) != "NOMBRE_ROUTER_2_4GHZ") {
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.println("[STA] Intentando conectar al router 2.4 GHz...");
  } else {
    Serial.println("[STA] Completa WIFI_SSID en secrets.h para usar Firebase.");
  }
}

void procesarResultadoFirebase(AsyncResult& resultado);

void depurarAutenticacion(AsyncResult& resultado) {
  if (resultado.isError()) {
    Firebase.printf("[Firebase Auth] %s\n",
      resultado.error().message().c_str());
  }
  if (resultado.isEvent()) {
    Firebase.printf("[Firebase Auth] %s\n",
      resultado.eventLog().message().c_str());
  }
}

void iniciarFirebase() {
  if (firebaseIniciado || WiFi.status() != WL_CONNECTED) return;

  if (String(FIREBASE_API_KEY).length() == 0 ||
      String(FIREBASE_DATABASE_URL).indexOf("TU_DATABASE_URL") >= 0 ||
      String(DEVICE_EMAIL).indexOf("example.com") >= 0 ||
      String(DEVICE_PASSWORD).length() < 8) {
    Serial.println("[Firebase] Completa secrets.h antes de habilitar RTDB.");
    return;
  }

  // Configuracion de laboratorio basada en el ejemplo oficial ESP8266.
  // Para produccion, sustituir setInsecure() por validacion de certificado.
  sslClient.setInsecure();
  sslClient.setBufferSizes(4096, 1024);

  Serial.println("[Firebase] Inicializando FirebaseClient...");
  initializeApp(firebaseClient, firebaseApp,
                 getAuth(userAuth), depurarAutenticacion, "authTask");

  firebaseApp.getApp<RealtimeDatabase>(database);
  database.url(FIREBASE_DATABASE_URL);

  firebaseIniciado = true;
  Serial.println("[Firebase] Cliente RTDB inicializado.");
}

void solicitarSecuenciaInicial() {
  if (!firebaseApp.ready() || lecturaInicialConfirmacionPendiente) return;

  lecturaInicialConfirmacionPendiente = true;
  database.get(firebaseClient,
               "/acceso/secuenciaComandoConfirmada",
               procesarResultadoFirebase,
               false,
               "initialAck");
}

long long timestampEpochMs() {
  time_t ahora = time(nullptr);
  // Sin sincronizacion NTP no se publica un timestamp falso como si fuera actual.
  if (ahora < 1700000000) return 0;
  return static_cast<long long>(ahora) * 1000LL;
}

void publicarTelemetria() {
  if (!firebaseApp.ready()) return;

  const long long timestampActual = timestampEpochMs();
  String sensores = "{";
  sensores += "\"distancia\":" + String(distanciaCm) + ",";
  sensores += "\"luz\":" + String(lecturaLuz) + ",";
  sensores += "\"luzAdc\":" + String(lecturaLuzAdc) + ",";
  sensores += "\"barrera\":\"" + estadoBarrera + "\",";
  sensores += "\"modo\":\"" + modoSistema + "\",";
  sensores += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  sensores += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  sensores += "\"actualizadoEn\":" + String(timestampActual);
  sensores += "}";

  database.set<object_t>(firebaseClient,
      "/sensores", object_t(sensores),
      procesarResultadoFirebase, "writeSensors");

  String acceso = "{";
  acceso += "\"barrera\":\"" + estadoBarrera + "\",";
  acceso += "\"barreraAbierta\":";
  acceso += (estadoBarrera == "abierta" ? "true" : "false");
  acceso += ",";
  acceso += "\"anguloServo\":";
  acceso += String(estadoBarrera == "abierta" ? ANGULO_SERVO_ABIERTO : ANGULO_SERVO_CERRADO);
  acceso += ",";
  acceso += "\"modo\":\"" + modoSistema + "\",";
  acceso += "\"motivo\":\"" + motivoEstado + "\",";
  acceso += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  acceso += "\"secuenciaComandoConfirmada\":" + numero64(ultimaSecuenciaConfirmada) + ",";
  acceso += "\"actualizadoEn\":" + String(timestampActual);
  acceso += "}";

  database.set<object_t>(firebaseClient,
      "/acceso", object_t(acceso),
      procesarResultadoFirebase, "writeAccess");
}

void aplicarComandoFirebase(const String& json) {
  String seqTexto = campoJsonNumero(json, "seq");
  String timestampTexto = campoJsonNumero(json, "timestamp");
  String comando = campoJsonString(json, "comando");
  String payload = campoJsonString(json, "payload");
  String checksum = campoJsonString(json, "checksum");

  if (seqTexto.length() == 0 || timestampTexto.length() == 0 ||
      comando.length() == 0 || checksum.length() == 0) {
    return;
  }

  unsigned long long seq = strtoull(seqTexto.c_str(), NULL, 10);
  unsigned long long timestamp = strtoull(timestampTexto.c_str(), NULL, 10);

  if (seq <= ultimaSecuenciaConfirmada) return;

  String esperado = crearChecksum(seq, comando, payload, timestamp);
  if (!checksum.equalsIgnoreCase(esperado)) {
    Serial.println("[Firebase] Comando rechazado: checksum incorrecto.");
    return;
  }

  if (comando == "ABRIR") {
    modoManual = true;
    modoSistema = "manual_abierta";
    abrirBarrera("comando_firebase_android");
  } else if (comando == "CERRAR") {
    modoManual = true;
    modoSistema = "manual_cerrada";
    cerrarBarrera("comando_firebase_android");
  } else if (comando == "AUTO") {
    modoManual = false;
    modoSistema = "automatico";
    ultimaDeteccion = millis();
    actualizarSensores();
    evaluarModoAutomatico(millis());
  } else {
    Serial.println("[Firebase] Comando no soportado.");
    return;
  }

  // Confirmar despues de ejecutar fisicamente el comando.
  ultimaSecuenciaConfirmada = seq;
  publicarTelemetria();

  Serial.print("[Firebase] Comando ejecutado y confirmado: ");
  Serial.println(numero64(seq));
}

void procesarResultadoFirebase(AsyncResult& resultado) {
  if (!resultado.isResult()) return;

  String tarea = resultado.uid();

  if (resultado.isError()) {
    Firebase.printf("[Firebase] Error en %s: %s\n",
      tarea.c_str(), resultado.error().message().c_str());

    if (tarea == "initialAck") {
      ultimaSecuenciaConfirmada = 0;
      lecturaInicialConfirmacionPendiente = false;
      secuenciaInicializada = true;
    }
    if (tarea == "readCommand") {
      lecturaComandoPendiente = false;
    }
    return;
  }

  if (resultado.isEvent()) {
    Firebase.printf("[Firebase] Evento %s: %s\n",
      tarea.c_str(), resultado.eventLog().message().c_str());
  }

  if (resultado.available()) {
    String respuesta = resultado.c_str();

    if (tarea == "initialAck") {
      respuesta.trim();
      ultimaSecuenciaConfirmada = strtoull(respuesta.c_str(), NULL, 10);
      lecturaInicialConfirmacionPendiente = false;
      secuenciaInicializada = true;

      Serial.print("[Firebase] Ultima secuencia confirmada: ");
      Serial.println(numero64(ultimaSecuenciaConfirmada));
    } else if (tarea == "readCommand") {
      lecturaComandoPendiente = false;
      aplicarComandoFirebase(respuesta);
    }
  }
}

void consultarComandosFirebase() {
  if (!firebaseApp.ready() || !secuenciaInicializada || lecturaComandoPendiente) return;

  lecturaComandoPendiente = true;
  database.get(firebaseClient,
               "/comandos/ultimo",
               procesarResultadoFirebase,
               false,
               "readCommand");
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
  modoManual = false;
  modoSistema = "automatico";
  cerrarBarrera("inicio");

  iniciarWiFi();
  configurarServidorHttp();

  Serial.println("========================================");
  Serial.println("WeMos listo para Android por HTTP");
  Serial.println("URL local: http://192.168.4.1/estado");
  Serial.println("Modo automatico por proximidad: <= 20 cm");
  Serial.println("Cierre automatico: 3 s sin deteccion");
  Serial.println("HTTP: /estado /abrir /cerrar /auto");
  Serial.println("Firebase requiere router 2.4 GHz con Internet");
  Serial.println("========================================");
}

void loop() {
  server.handleClient();

  unsigned long ahora = millis();

  if (ahora - ultimaLecturaSensores >= INTERVALO_SENSORES) {
    ultimaLecturaSensores = ahora;
    actualizarSensores();
    evaluarModoAutomatico(ahora);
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

  if (!staConectado &&
      String(WIFI_SSID).length() > 0 &&
      String(WIFI_SSID) != "NOMBRE_ROUTER_2_4GHZ" &&
      ahora - ultimoReintentoWifi >= INTERVALO_REINTENTO_WIFI) {
    ultimoReintentoWifi = ahora;
    WiFi.reconnect();
  }

  if (staConectado && !firebaseIniciado) {
    iniciarFirebase();
  }

  if (ahora - ultimoDiagnostico >= 1000) {
    ultimoDiagnostico = ahora;

    Serial.print("[SENSORES] Distancia: ");
    if (distanciaCm == 999) {
      Serial.print("999 cm (SIN ECO / tiempo de espera agotado)");
    } else {
      Serial.print(distanciaCm);
      Serial.print(" cm");
    }

    Serial.print(" | LDR (brillo): ");
    Serial.print(lecturaLuz);
    Serial.print("/");
    Serial.print(LDR_BRILLO_MAXIMO);
    Serial.print(" | ADC bruto A0: ");
    Serial.print(lecturaLuzAdc);

    Serial.print(" | Barrera: ");
    Serial.print(estadoBarrera);

    Serial.print(" | Servo solicitado: ");
    Serial.print(estadoBarrera == "abierta" ? ANGULO_SERVO_ABIERTO : ANGULO_SERVO_CERRADO);
    Serial.print(" grados");

    Serial.print(" | LED rojo: ");
    Serial.print(estadoBarrera == "abierta" ? "APAGADO" : "ENCENDIDO");

    Serial.print(" | LED verde: ");
    Serial.print(estadoBarrera == "abierta" ? "ENCENDIDO" : "APAGADO");

    Serial.print(" | Modo: ");
    Serial.println(modoSistema);

    Serial.print("[DIAG HC-SR04] ECHO us por intento: ");
    for (uint8_t i = 0; i < 3; i++) {
      Serial.print(duracionesEcoUs[i]);
      if (i < 2) Serial.print(" / ");
    }
    Serial.print(" | ecos validos: ");
    Serial.print(ecosValidosUltimaMedicion);
    Serial.println("/3");

    if (ecosValidosUltimaMedicion == 0) {
      Serial.println("[DIAG HC-SR04] No se recibio un pulso ECHO valido en D2. Revisar alimentacion, GND comun, TRIG D1, ECHO D2, orientacion/rango del objeto y nivel logico de ECHO.");
    }

    Serial.print("[DIAG LDR] ADC bruto A0: ");
    Serial.print(lecturaLuzAdc);
    Serial.print(" | brillo normalizado: ");
    Serial.print(lecturaLuz);
    Serial.print("/");
    Serial.println(LDR_BRILLO_MAXIMO);
    if (lecturaLuzAdc <= LDR_ADC_OSCURO) {
      Serial.println("[DIAG LDR] Nivel oscuro: escala visual en el minimo 200.");
    } else if (lecturaLuzAdc >= LDR_ADC_CLARO) {
      Serial.println("[DIAG LDR] Nivel muy iluminado: escala visual limitada a 850.");
    }
  }

  if (firebaseIniciado) {
    firebaseApp.loop();

    if (firebaseApp.ready()) {
      if (!secuenciaInicializada && !lecturaInicialConfirmacionPendiente) {
        solicitarSecuenciaInicial();
      }

      if (ahora - ultimaConsultaComando >= INTERVALO_COMANDO) {
        ultimaConsultaComando = ahora;
        consultarComandosFirebase();
      }

      if (ahora - ultimaPublicacion >= INTERVALO_FIREBASE) {
        ultimaPublicacion = ahora;
        publicarTelemetria();
      }
    }
  }

  yield();
}
