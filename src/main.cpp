#include <Arduino.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "config.h"
#include "config_validation.h"
#include "devices.h"
#include "web_page.h"
#include "web_script.h"
#include "web_style.h"

WebServer server(80);

const IPAddress masterIp(WIFI_IP_MESTRE);
const IPAddress gateway(WIFI_GATEWAY);
const IPAddress subnet(WIFI_SUBNET);

std::vector<std::vector<uint8_t>> slaveStates;
std::vector<unsigned long> slaveLastCommunication;
std::vector<bool> slaveHasReported;

const uint8_t button12 = 12;
const uint8_t button14 = 14;
const uint16_t touchThreshold = 40U;
const unsigned long connectionTimeoutMs = 5000UL;
const unsigned long debounceMs = 50UL;
const uint32_t maxSlavePulseMs = 10000UL;
const uint16_t slaveConnectTimeoutMs = 500U;
const uint16_t slaveResponseTimeoutMs = 750U;

bool lastButton12 = false;
bool lastButton14 = false;
bool stableButton12 = false;
bool stableButton14 = false;
unsigned long lastDebounce12 = 0;
unsigned long lastDebounce14 = 0;

int findDeviceIndex(uint8_t pin, const DeviceConfig *devices, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (devices[i].pin == pin) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

int findSlaveIndex(int id) {
  for (size_t i = 0; i < SLAVE_MODULE_COUNT; ++i) {
    if (SLAVE_MODULES[i].id == id) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

bool sameIpAddress(const IPAddress &left, const IPAddress &right) {
  for (size_t octet = 0; octet < 4; ++octet) {
    if (left[octet] != right[octet]) {
      return false;
    }
  }
  return true;
}

bool validateConfiguration() {
  if (!hasValidUniqueOutputPins(MASTER_DEVICES, MASTER_DEVICE_COUNT)) {
    Serial.println(F("Configuracao invalida: GPIO mestre duplicado ou nao utilizavel como saida."));
    return false;
  }
  for (size_t device = 0; device < MASTER_DEVICE_COUNT; ++device) {
    const DeviceConfig &config = MASTER_DEVICES[device];
    if (config.room == nullptr || config.name == nullptr ||
        config.room[0] == '\0' || config.name[0] == '\0' ||
        config.mode != DeviceMode::Toggle || config.pulseMs != 0) {
      Serial.printf("Configuracao invalida: metadados ou modo do GPIO mestre %u.\n",
                    static_cast<unsigned>(config.pin));
      return false;
    }
  }
  if (!hasUniqueSlaveIds(SLAVE_MODULES, SLAVE_MODULE_COUNT)) {
    Serial.println(F("Configuracao invalida: ID de escravo duplicado."));
    return false;
  }

  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) {
    const SlaveConfig &slave = SLAVE_MODULES[module];
    if (!isValidSlaveId(slave.id, slave.ip[3])) {
      Serial.printf("Configuracao invalida: ID %u deve corresponder ao ultimo octeto do IP.\n",
                    static_cast<unsigned>(slave.id));
      return false;
    }
    if (sameIpAddress(slave.ip, masterIp)) {
      Serial.printf("Configuracao invalida: IP do escravo %u conflita com o mestre.\n",
                    static_cast<unsigned>(slave.id));
      return false;
    }
    if (!hasValidUniqueOutputPins(slave.devices, slave.devices.size())) {
      Serial.printf("Configuracao invalida: GPIO duplicado ou nao utilizavel no escravo %u.\n",
                    static_cast<unsigned>(slave.id));
      return false;
    }

    for (size_t device = 0; device < slave.devices.size(); ++device) {
      const DeviceConfig &config = slave.devices[device];
      if (config.room == nullptr || config.name == nullptr ||
          config.room[0] == '\0' || config.name[0] == '\0' ||
          (config.mode != DeviceMode::Toggle && config.mode != DeviceMode::Pulse)) {
        Serial.printf("Configuracao invalida: metadados ou modo no escravo %u.\n",
                      static_cast<unsigned>(slave.id));
        return false;
      }
      if (config.mode == DeviceMode::Toggle && config.pulseMs != 0) {
        Serial.printf("Configuracao invalida: modo toggle com duracao de pulso no escravo %u, GPIO %u.\n",
                      static_cast<unsigned>(slave.id),
                      static_cast<unsigned>(config.pin));
        return false;
      }
      if (config.mode == DeviceMode::Pulse &&
          (config.pulseMs == 0 || config.pulseMs > maxSlavePulseMs)) {
        Serial.printf("Configuracao invalida: pulso fora do intervalo no escravo %u, GPIO %u.\n",
                      static_cast<unsigned>(slave.id),
                      static_cast<unsigned>(config.pin));
        return false;
      }
    }

    for (size_t previous = 0; previous < module; ++previous) {
      if (sameIpAddress(SLAVE_MODULES[previous].ip, slave.ip)) {
        Serial.printf("Configuracao invalida: IP de escravo duplicado (%s).\n",
                      slave.ip.toString().c_str());
        return false;
      }
    }
  }
  return true;
}

bool parseIntegerArgument(const char *name, int &value) {
  if (!server.hasArg(name)) {
    return false;
  }
  const String raw = server.arg(name);

  if (raw.length() == 0) {
    return false;
  }
  char *end = nullptr;
  const long parsed = strtol(raw.c_str(), &end, 10);
   if (end == raw.c_str() || *end != '\0' || parsed < INT_MIN || parsed > INT_MAX) {
    return false;
  }
  value = static_cast<int>(parsed);
  return true;
}

bool isSlaveOnline(size_t index) {
  return index < slaveHasReported.size() && slaveHasReported[index] && millis() - slaveLastCommunication[index] < connectionTimeoutMs;
}

void appendJsonValue(String &json, bool &first, const char *key, int value) {
  if (!first) {
    json += ',';
  }
  first = false;
  json += '"';
  json += key;
  json += F("\":");
  json += value;
}

String buildStatusJson() {
  String json;
  size_t slaveDeviceCount = 0;
  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) {
    slaveDeviceCount += SLAVE_MODULES[module].devices.size();
  }
  json.reserve(64 + (MASTER_DEVICE_COUNT + slaveDeviceCount + SLAVE_MODULE_COUNT) * 24);
  json += '{';
  bool first = true;
  char key[32];
  for (size_t i = 0; i < MASTER_DEVICE_COUNT; ++i) {
    snprintf(key, sizeof(key), "m%u", static_cast<unsigned>(MASTER_DEVICES[i].pin));
    appendJsonValue(json, first, key, digitalRead(MASTER_DEVICES[i].pin) == HIGH ? 1 : 0);
  }

  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) {
    const SlaveConfig &slave = SLAVE_MODULES[module];
    const uint8_t id = slave.id;
    snprintf(key, sizeof(key), "c%u", static_cast<unsigned>(id));
    appendJsonValue(json, first, key, isSlaveOnline(module) ? 1 : 0);

    for (size_t device = 0; device < slave.devices.size(); ++device) {
      snprintf(key, sizeof(key), "e%u_p%u", static_cast<unsigned>(id), static_cast<unsigned>(slave.devices[device].pin));
      appendJsonValue(json, first, key, slaveStates[module][device]);
    }
  }

  json += '}';
  return json;
}
void sendError(int statusCode, const char *message) 
{
  server.send(statusCode, "text/plain; charset=utf-8", message);
}

bool requireAuthentication() 
{
  if (strlen(WEB_AUTH_USERNAME) == 0 || strlen(WEB_AUTH_PASSWORD) == 0) {
    sendError(503, "Configure WEB_AUTH_USERNAME e WEB_AUTH_PASSWORD em config.h.");
    return false;
  }

  if (!server.authenticate(WEB_AUTH_USERNAME, WEB_AUTH_PASSWORD)) {
    server.requestAuthentication(BASIC_AUTH, "Painel ESP32");
    return false;
  }
  return true;
}

void handleRoot() {
  if (!requireAuthentication()) return;
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.send(200, "text/html; charset=utf-8", buildDashboardHtml());
}

void handleStatus() {
  if (!requireAuthentication()) return;
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.send(200, "application/json; charset=utf-8", buildStatusJson());
}

void handleStyle() 
{
  if (!requireAuthentication()) return;
  server.sendHeader("Cache-Control", "public, max-age=3600");
  server.send_P(200, "text/css; charset=utf-8", WEB_STYLE);
}

void handleScript() {
  if (!requireAuthentication()) return;
  server.sendHeader("Cache-Control", "public, max-age=3600");
  server.send_P(200, "application/javascript; charset=utf-8", WEB_SCRIPT);
}

void handleToggleMaster() {
  if (!requireAuthentication()) return;
  int pin = 0;
  int state = 0;
  if (!parseIntegerArgument("pino", pin) || !parseIntegerArgument("status", state) || (state != 0 && state != 1)) {
    sendError(400, "Informe pino e status (0 ou 1).");
    return;
  }
  if (pin < 0 || pin > UINT8_MAX) {
    sendError(400, "Pino do mestre inválido.");
    return;
  }
  const int deviceIndex = findDeviceIndex(static_cast<uint8_t>(pin), MASTER_DEVICES, MASTER_DEVICE_COUNT);
  if (deviceIndex < 0) 
  {
    sendError(400, "Pino do mestre inválido.");
    return;
  }
  digitalWrite(MASTER_DEVICES[deviceIndex].pin, state == 1 ? HIGH : LOW);
  server.send(200, "text/plain; charset=utf-8", "OK");
}

void handleSlaveCommand(bool pulse){
  if (!requireAuthentication()) return;
  int id = 0;
  int pin = 0;
  if (!parseIntegerArgument("esp", id) || !parseIntegerArgument("pino", pin)) {
    sendError(400, "Informe os parâmetros esp e pino.");
    return;
  }

  if (pin < 0 || pin > UINT8_MAX) {
    sendError(400, "Pino escravo inválido.");
    return;
  }
 
  const int moduleIndex = findSlaveIndex(id);
  const int deviceIndex = moduleIndex < 0 ? -1 : findDeviceIndex(
    static_cast<uint8_t>(pin),
    SLAVE_MODULES[moduleIndex].devices.data(),
    SLAVE_MODULES[moduleIndex].devices.size());

  if (moduleIndex < 0 || deviceIndex < 0) {
    sendError(400, "Módulo ou pino escravo inválido.");
    return;
  }
  const DeviceConfig &device = SLAVE_MODULES[moduleIndex].devices[deviceIndex];
  if ((device.mode == DeviceMode::Pulse) != pulse) {
    sendError(409, "O comando não corresponde ao modo configurado para esta saída.");
    return;
  }
  if (pulse && (device.pulseMs == 0 || device.pulseMs > maxSlavePulseMs)) {
    sendError(503, "Configure uma duração de pulso entre 1 e 10000 ms.");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    sendError(503, "O mestre está desconectado do Wi-Fi.");
    return;
  }
  HTTPClient remote;
  String url;
  url.reserve(64);
  url += F("http://");
  url += SLAVE_MODULES[moduleIndex].ip.toString();
  url += pulse ? F("/pulse") : F("/toggle");
  if (!remote.begin(url)) {
    sendError(502, "Não foi possível iniciar a comunicação com o escravo.");
    return;
  }
  remote.setConnectTimeout(slaveConnectTimeoutMs);
  remote.setTimeout(slaveResponseTimeoutMs);
  remote.setAuthorization(WEB_AUTH_USERNAME, WEB_AUTH_PASSWORD);
  remote.addHeader("Content-Type", "application/x-www-form-urlencoded");
  String payload;
  payload.reserve(32);
  payload += F("pino=");
  payload += pin;
  if (pulse) {
    payload += F("&duracao=");
    payload += device.pulseMs;
  }
  const int responseCode = remote.POST(payload);
  remote.end();
  if (responseCode < 200 || responseCode >= 300) {
    Serial.printf("Falha ao encaminhar comando ao escravo %d (HTTP %d).\n", id, responseCode);
    sendError(502, "O escravo não confirmou o comando.");
    return;
  }

  if (pulse) {
    slaveStates[moduleIndex][deviceIndex] = 1;
    slaveLastCommunication[moduleIndex] = millis();
    slaveHasReported[moduleIndex] = true;
  }
  server.send(200, "text/plain; charset=utf-8", "OK");
}

void handleToggleSlave() {
  handleSlaveCommand(false);
}

void handlePulseSlave() {
  handleSlaveCommand(true);
}

void handleUpdateSlaveStatus() {
  if (!requireAuthentication()) return;
  int id = 0;
  int pin = 0;

  if (!parseIntegerArgument("esp", id) || !parseIntegerArgument("pino", pin) ||!server.hasArg("status")) {
    sendError(400, "Informe esp, pino e status (0 ou 1).");
    return;
  }
  const String rawStatus = server.arg("status");
  if (rawStatus != "0" && rawStatus != "1") {
    sendError(400, "O status deve ser 0 ou 1.");
    return;
  }
  if (pin < 0 || pin > UINT8_MAX) {
    sendError(400, "Pino escravo inválido.");
    return;
  }
  const int moduleIndex = findSlaveIndex(id);
  const int deviceIndex = moduleIndex < 0 ? -1 : findDeviceIndex(
    static_cast<uint8_t>(pin),
    SLAVE_MODULES[moduleIndex].devices.data(),
    SLAVE_MODULES[moduleIndex].devices.size());
  if (moduleIndex < 0 || deviceIndex < 0) {
    sendError(400, "Módulo ou pino escravo inválido.");
    return;
  }
  slaveStates[moduleIndex][deviceIndex] = rawStatus == "1" ? 1 : 0;
  slaveLastCommunication[moduleIndex] = millis();
  slaveHasReported[moduleIndex] = true;
  server.send(200, "text/plain; charset=utf-8", "OK");
}

void processButton(int button, uint8_t led, bool &lastState,bool &stableState, unsigned long &lastDebounce) {
  const bool reading = touchRead(button) < touchThreshold;
  if (reading != lastState) {
    lastDebounce = millis();
  }

  if (millis() - lastDebounce > debounceMs && reading != stableState) {
    stableState = reading;
    if (stableState) {
      digitalWrite(led, !digitalRead(led));
    }
  }
  lastState = reading;
}

void maintainWiFi() {
  static unsigned long lastAttempt = 0;
  if (WiFi.status() == WL_CONNECTED || millis() - lastAttempt < 5000UL) {
    return;
  }
  lastAttempt = millis();
  Serial.println(F("Tentando reconectar ao Wi-Fi..."));
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void setup() 
{
  Serial.begin(115200);
  if (!validateConfiguration()) {
    Serial.println(F("Servidor nao iniciado. Corrija include/devices.h e reinicie."));
    while (true) {
      delay(1000);
    }
  }

  for (size_t i = 0; i < MASTER_DEVICE_COUNT; ++i) {
    pinMode(MASTER_DEVICES[i].pin, OUTPUT);
  }

  pinMode(25, OUTPUT);
  digitalWrite(25, LOW);
  pinMode(26, OUTPUT);
  digitalWrite(26, LOW);
  pinMode(button12, INPUT);
  pinMode(button14, INPUT);
  Serial.println(F("Aviso: GPIO 12 e pino de strap de boot em ESP32 classico; valide o circuito e os reinicios."));
  slaveStates.resize(SLAVE_MODULE_COUNT);
  for (size_t i = 0; i < SLAVE_MODULE_COUNT; ++i) {
    slaveStates[i].assign(SLAVE_MODULES[i].devices.size(), 0);
  }
  slaveLastCommunication.assign(SLAVE_MODULE_COUNT, 0);
  slaveHasReported.assign(SLAVE_MODULE_COUNT, false);

  WiFi.mode(WIFI_STA);
  if (!WiFi.config(masterIp, gateway, subnet)) 
{
    Serial.println(F("Erro ao configurar o IP fixo do mestre."));
  }
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/style.css", HTTP_GET, handleStyle);
  server.on("/app.js", HTTP_GET, handleScript);
  server.on("/api/master/toggle", HTTP_POST, handleToggleMaster);
  server.on("/api/slave/toggle", HTTP_POST, handleToggleSlave);
  server.on("/api/slave/pulse", HTTP_POST, handlePulseSlave);
  server.on("/updateSlaveStatus", HTTP_POST, handleUpdateSlaveStatus);
  server.on("/api/slave/status", HTTP_POST, handleUpdateSlaveStatus);
  server.onNotFound([]() {
    if (!requireAuthentication()) return;
    sendError(404, "Rota não encontrada.");
  }
);
  server.begin();
  Serial.println(F("Servidor web inicializado."));
}

void loop() {
  server.handleClient();
  maintainWiFi();
  processButton(button12, 25, lastButton12, stableButton12, lastDebounce12);
  processButton(button14, 26, lastButton14, stableButton14, lastDebounce14);
}
