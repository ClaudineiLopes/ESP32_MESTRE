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
#include "devices.h"
#include "web_page.h"
#include "web_script.h"
#include "web_style.h"

WebServer server(80);

// Configuração fixa da rede do mestre para manter o ESP32 sempre no mesmo IP.
const IPAddress masterIp(WIFI_IP_MESTRE);
const IPAddress gateway(WIFI_GATEWAY);
const IPAddress subnet(WIFI_SUBNET);

// Estruturas auxiliares para acompanhar o estado dos módulos escravos.
// Cada módulo possui um vetor de estados por GPIO e timestamps de comunicação.
std::vector<std::vector<uint8_t>> slaveStates;
std::vector<unsigned long> slaveLastCommunication;
std::vector<bool> slaveHasReported;

// Sensores touch nos GPIOs 12 e 14 para alternar as saídas locais.
const uint8_t button12 = 12;
const uint8_t button14 = 14;
const uint16_t touchThreshold = 40U;
const unsigned long connectionTimeoutMs = 5000UL;
const unsigned long debounceMs = 50UL;
const uint32_t maxSlavePulseMs = 10000UL;

bool lastButton12 = false;
bool lastButton14 = false;
bool stableButton12 = false;
bool stableButton14 = false;
unsigned long lastDebounce12 = 0;
unsigned long lastDebounce14 = 0;

// Procura um dispositivo por GPIO dentro de um array de DeviceConfig.
// Retorna o índice correspondente ou -1 quando o pino não existe.
int findDeviceIndex(uint8_t pin, const DeviceConfig *devices, size_t count) 
{ // Itera sobre todos os dispositivos configurados.
  for (size_t i = 0; i < count; ++i) 
  { // Compara o pino do dispositivo na configuração com o pino fornecido.
    if (devices[i].pin == pin) 
    { // Retorna o índice do dispositivo correspondente ao pino fornecido.
      return static_cast<int>(i);
    }
  }
  return -1;
}

// Localiza um módulo escravo pelo seu ID configurado em SLAVE_MODULES.
int findSlaveIndex(int id) 
{
  // Itera sobre todos os módulos escravos configurados.
  for (size_t i = 0; i < SLAVE_MODULE_COUNT; ++i) 
  { // Compara o ID do módulo escravo na configuração com o ID fornecido.
    if (SLAVE_MODULES[i].id == id) 
    { // Retorna o índice do módulo escravo correspondente ao ID fornecido.
      return static_cast<int>(i);
    }
  }
  return -1;
}

// Lê um parâmetro HTTP (query string ou formulário) e valida se é inteiro válido.
bool parseIntegerArgument(const char *name, int &value) 
{ // Verifica se o argumento existe na requisição.
  if (!server.hasArg(name)) 
  {
    return false;
  }
  // Obtém o valor do argumento como String.
  const String raw = server.arg(name);
  //
  if (raw.length() == 0) 
  {
    return false;
  }
  // Ponteiro para o final da string após a conversão, usado para validar a conversão.
  char *end = nullptr;
  // Converte a string para long usando strtol, que permite detectar erros de conversão.
  const long parsed = strtol(raw.c_str(), &end, 10);
  // Verifica se a conversão foi bem-sucedida e se o valor está dentro do intervalo de int.
  if (end == raw.c_str() || *end != '\0' || parsed < INT_MIN || parsed > INT_MAX) 
  {
    return false;
  }

  value = static_cast<int>(parsed);
  return true;
}

// Verifica se o módulo ainda está online dentro do tempo de timeout.
bool isSlaveOnline(size_t index) 
{
  // Verifica se o índice está dentro dos limites e se o módulo reportou comunicação recentemente.
  return index < slaveHasReported.size() && slaveHasReported[index] && millis() - slaveLastCommunication[index] < connectionTimeoutMs;
}

// Adiciona um item ao JSON do status, com separador de vírgula e nome da chave.
void appendJsonValue(String &json, bool &first, const char *key, int value) 
{
  if (!first) 
  {
    json += ',';
  }
  first = false;
  // Adiciona a chave e o valor ao JSON, garantindo que a chave seja uma string válida.
  json += '"';
  json += key;
  json += F("\":");
  json += value;
}

// Monta o JSON de status consumido pelo painel web.
// Inclui GPIOs do mestre e estado/disponibilidade dos módulos escravos.
String buildStatusJson() 
{
  String json;
  // Reserva espaço suficiente para o JSON, evitando realocações desnecessárias.
  size_t slaveDeviceCount = 0;
  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) 
  {
    slaveDeviceCount += SLAVE_MODULES[module].devices.size();
  }
  json.reserve(64 + (MASTER_DEVICE_COUNT + slaveDeviceCount + SLAVE_MODULE_COUNT) * 24);
  json += '{';
  bool first = true;
  char key[32];
  // Para cada dispositivo mestre, adiciona o estado do pino ao JSON.
  for (size_t i = 0; i < MASTER_DEVICE_COUNT; ++i) 
  {
    // Cria a chave JSON no formato "m<pin>" para cada pino do mestre.
    snprintf(key, sizeof(key), "m%u", static_cast<unsigned>(MASTER_DEVICES[i].pin));
    // Adiciona o estado do pino do mestre ao JSON, usando digitalRead para obter o valor atual.
    appendJsonValue(json, first, key, digitalRead(MASTER_DEVICES[i].pin) == HIGH ? 1 : 0);
  }

  // Para cada módulo escravo, adiciona o estado de conexão e os estados dos pinos ao JSON.
  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) 
  {
    // Obtém o ID do módulo escravo a partir da configuração.
    const SlaveConfig &slave = SLAVE_MODULES[module];
    const uint8_t id = slave.id;
    // Cria a chave JSON no formato "c<id>" para indicar o estado de conexão do módulo escravo.
    snprintf(key, sizeof(key), "c%u", static_cast<unsigned>(id));
    // Adiciona o estado de conexão do módulo escravo ao JSON, usando a função isSlaveOnline para determinar se o módulo está online.
    appendJsonValue(json, first, key, isSlaveOnline(module) ? 1 : 0);

    // Para cada pino do módulo escravo, adiciona o estado ao JSON.
    for (size_t device = 0; device < slave.devices.size(); ++device) 
    {
      // Cria a chave JSON no formato "e<id>_p<pin>" para cada pino do módulo escravo.
      snprintf(key, sizeof(key), "e%u_p%u", static_cast<unsigned>(id), static_cast<unsigned>(slave.devices[device].pin));
      // Adiciona o estado do pino do módulo escravo ao JSON, usando o vetor de estados em memória.
      appendJsonValue(json, first, key, slaveStates[module][device]);
    }
  }

  json += '}';
  return json;
}

// Envia uma resposta HTTP de erro padrão em texto simples.
void sendError(int statusCode, const char *message) 
{
  
  server.send(statusCode, "text/plain; charset=utf-8", message);
}

// Valida as credenciais HTTP Basic antes de permitir acesso às rotas do painel.
bool requireAuthentication() 
{
  if (strlen(WEB_AUTH_USERNAME) == 0 || strlen(WEB_AUTH_PASSWORD) == 0) 
  {
    // Se as credenciais não estiverem definidas, retorna erro 503 (Service Unavailable).
    sendError(503, "Configure WEB_AUTH_USERNAME e WEB_AUTH_PASSWORD em config.h.");
    return false;
  }

  if (!server.authenticate(WEB_AUTH_USERNAME, WEB_AUTH_PASSWORD)) 
  {
    // Solicita autenticação HTTP Basic com o realm "Painel ESP32".
    server.requestAuthentication(BASIC_AUTH, "Painel ESP32");
    return false;
  }
  return true;
}

// Serve a página principal do painel web.
void handleRoot() 
{
  if (!requireAuthentication()) return;
  // Define o cabeçalho Cache-Control para evitar cache do HTML dinâmico.
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  // Envia o HTML do painel web gerado dinamicamente com base na configuração dos dispositivos.
  server.send(200, "text/html; charset=utf-8", buildDashboardHtml());
}

// Expõe o estado atual em JSON para o frontend atualizar os controles.
void handleStatus() 
{
  if (!requireAuthentication()) return;
  // Define o cabeçalho Cache-Control para evitar cache do JSON de status.
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  // Envia o JSON de status do mestre e dos módulos escravos.
  server.send(200, "application/json; charset=utf-8", buildStatusJson());
}

// Entrega o CSS do painel.
void handleStyle() 
{
  if (!requireAuthentication()) return;
  // Define o cabeçalho Cache-Control para permitir cache do CSS por 1 hora.
  server.sendHeader("Cache-Control", "public, max-age=3600");
  // Envia o CSS do painel web a partir da memória flash.
  server.send_P(200, "text/css; charset=utf-8", WEB_STYLE);
}

// Entrega o JavaScript que controla os switches e sincroniza o painel.
void handleScript() 
{
  if (!requireAuthentication()) return;
  // Define o cabeçalho Cache-Control para permitir cache do JavaScript por 1 hora.
  server.sendHeader("Cache-Control", "public, max-age=3600");
  // Envia o script JavaScript do painel web a partir da memória flash.
  server.send_P(200, "application/javascript; charset=utf-8", WEB_SCRIPT);
}

// Altera o estado de um GPIO do módulo mestre a partir do painel web.
void handleToggleMaster() 
{
  // Valida a autenticação antes de processar o comando.
  if (!requireAuthentication()) return;
  int pin = 0;
  int state = 0;
  // Valida se os parâmetros obrigatórios foram fornecidos na requisição.
  if (!parseIntegerArgument("pino", pin) || !parseIntegerArgument("status", state) || (state != 0 && state != 1)) 
  {
    sendError(400, "Informe pino e status (0 ou 1).");
    return;
  }
  // Valida se o pino está dentro do intervalo de uint8_t.
  if (pin < 0 || pin > UINT8_MAX) 
  {
    sendError(400, "Pino do mestre inválido.");
    return;
  }
  // Localiza o índice do dispositivo mestre correspondente ao pino fornecido.
  const int deviceIndex = findDeviceIndex(static_cast<uint8_t>(pin), MASTER_DEVICES, MASTER_DEVICE_COUNT);
  if (deviceIndex < 0) 
  {
    sendError(400, "Pino do mestre inválido.");
    return;
  }
  // Altera o estado do GPIO do mestre usando digitalWrite.
  digitalWrite(MASTER_DEVICES[deviceIndex].pin, state == 1 ? HIGH : LOW);
  // Confirma a alteração de estado com uma resposta HTTP 200 OK.
  server.send(200, "text/plain; charset=utf-8", "OK");
}

// Encaminha um comando de toggle ou pulso ao módulo escravo configurado.
void handleSlaveCommand(bool pulse)
{
  if (!requireAuthentication()) return;
  int id = 0;
  int pin = 0;
  // Valida se os parâmetros obrigatórios foram fornecidos na requisição.
  if (!parseIntegerArgument("esp", id) || !parseIntegerArgument("pino", pin)) 
  {
    sendError(400, "Informe os parâmetros esp e pino.");
    return;
  }
  // Valida se o pino está dentro do intervalo de uint8_t.
  if (pin < 0 || pin > UINT8_MAX) 
  {
    sendError(400, "Pino escravo inválido.");
    return;
  }
  // Localiza o índice do módulo escravo e do pino entre os dispositivos dele.
  const int moduleIndex = findSlaveIndex(id);
  const int deviceIndex = moduleIndex < 0 ? -1 : findDeviceIndex(
    static_cast<uint8_t>(pin),
    SLAVE_MODULES[moduleIndex].devices.data(),
    SLAVE_MODULES[moduleIndex].devices.size());
  // Valida se o módulo e o pino escravo existem na configuração.
  if (moduleIndex < 0 || deviceIndex < 0) 
  {
    sendError(400, "Módulo ou pino escravo inválido.");
    return;
  }
  const DeviceConfig &device = SLAVE_MODULES[moduleIndex].devices[deviceIndex];
  if ((device.mode == DeviceMode::Pulse) != pulse) 
  {
    sendError(409, "O comando não corresponde ao modo configurado para esta saída.");
    return;
  }
  if (pulse && (device.pulseMs == 0 || device.pulseMs > maxSlavePulseMs)) 
  {
    sendError(503, "Configure uma duração de pulso entre 1 e 10000 ms.");
    return;
  }
  // Monta a URL para enviar o comando ao módulo escravo.
  HTTPClient remote;
  String url;
  // Reserva espaço suficiente para a URL, evitando realocações desnecessárias.
  url.reserve(64);
  // Adiciona o protocolo HTTP à URL.
  url += F("http://");
  // Converte o endereço IP do módulo escravo para string e adiciona à URL.
  url += SLAVE_MODULES[moduleIndex].ip.toString();
  url += pulse ? F("/pulse") : F("/toggle");
  // Inicia a comunicação HTTP com o módulo escravo.
  if (!remote.begin(url)) 
  {
    sendError(502, "Não foi possível iniciar a comunicação com o escravo.");
    return;
  }
  // Define um tempo limite de conexão para o escravo.
  remote.setConnectTimeout(1500);
  // Define um tempo limite de resposta para o escravo.
  remote.setTimeout(2000);
  // Adiciona autenticação HTTP Basic para o escravo.
  remote.setAuthorization(WEB_AUTH_USERNAME, WEB_AUTH_PASSWORD);
  remote.addHeader("Content-Type", "application/x-www-form-urlencoded");
  String payload;
  payload.reserve(32);
  payload += F("pino=");
  payload += pin;
  if (pulse) 
  {
    payload += F("&duracao=");
    payload += device.pulseMs;
  }
  const int responseCode = remote.POST(payload);
  // Finaliza a conexão com o módulo escravo para liberar recursos.
  remote.end();
  // Valida se o escravo respondeu com sucesso (códigos HTTP 2xx).
  if (responseCode < 200 || responseCode >= 300) 
  {
    Serial.printf("Falha ao encaminhar comando ao escravo %d (HTTP %d).\n", id, responseCode);
    sendError(502, "O escravo não confirmou o comando.");
    return;
  }

  if (pulse) 
  {
    slaveStates[moduleIndex][deviceIndex] = 1;
    slaveLastCommunication[moduleIndex] = millis();
    slaveHasReported[moduleIndex] = true;
  }
  server.send(200, "text/plain; charset=utf-8", "OK");
}

void handleToggleSlave() 
{
  handleSlaveCommand(false);
}

void handlePulseSlave() 
{
  handleSlaveCommand(true);
}

// Recebe o relatório de estado enviado pelo escravo e atualiza o módulo em memória.
void handleUpdateSlaveStatus() 
{
  if (!requireAuthentication()) return;
  int id = 0;
  int pin = 0;
  // Valida se os parâmetros obrigatórios foram fornecidos na requisição.
  if (!parseIntegerArgument("esp", id) || !parseIntegerArgument("pino", pin) ||!server.hasArg("status")) 
  {
    sendError(400, "Informe esp, pino e status (0 ou 1).");
    return;
  }

  const String rawStatus = server.arg("status");
  // Valida se o status recebido é "0" ou "1".
  if (rawStatus != "0" && rawStatus != "1") 
  {
    sendError(400, "O status deve ser 0 ou 1.");
    return;
  }
  // Valida se o pino está dentro do intervalo de uint8_t.
  if (pin < 0 || pin > UINT8_MAX) 
  {
    sendError(400, "Pino escravo inválido.");
    return;
  }
  // Localiza o índice do módulo escravo e do pino entre os dispositivos dele.
  const int moduleIndex = findSlaveIndex(id);
  const int deviceIndex = moduleIndex < 0 ? -1 : findDeviceIndex(
    static_cast<uint8_t>(pin),
    SLAVE_MODULES[moduleIndex].devices.data(),
    SLAVE_MODULES[moduleIndex].devices.size());
  // Valida se o módulo e o pino escravo existem na configuração.
  if (moduleIndex < 0 || deviceIndex < 0) 
  {
    // Módulo ou pino escravo inválido.
    sendError(400, "Módulo ou pino escravo inválido.");
    return;
  }
  // Atualiza o estado do dispositivo escravo em memória com base no relatório recebido.
  slaveStates[moduleIndex][deviceIndex] = rawStatus == "1" ? 1 : 0;
  // Atualiza o timestamp da última comunicação do módulo escravo.
  slaveLastCommunication[moduleIndex] = millis();
  // Marca que o módulo escravo reportou seu status recentemente.
  slaveHasReported[moduleIndex] = true;
  // Confirma o recebimento do relatório de status do escravo.
  server.send(200, "text/plain; charset=utf-8", "OK");
}

// Lê o sensor touch nos GPIOs 12 e 14 com debounce e alterna a saída correspondente.
// O toque é interpretado como estado ativo quando o valor lido cai abaixo do threshold.
void processButton(int button, uint8_t led, bool &lastState,bool &stableState, unsigned long &lastDebounce) 
{
  // Lê o estado atual do botão usando touchRead e compara com o threshold definido.
  const bool reading = touchRead(button) < touchThreshold;
  // Se o estado lido mudou em relação ao último estado, atualiza o timestamp do último debounce.
  if (reading != lastState) 
  {
    // Se o estado lido mudou, atualiza o timestamp do último debounce.
    lastDebounce = millis();
  }
  // Se o tempo de debounce passou e o estado lido é diferente do estado estável, atualiza o estado estável.
  if (millis() - lastDebounce > debounceMs && reading != stableState) 
  {
    // Atualiza o estado estável do botão após o tempo de debounce.
    stableState = reading;
    // Se o estado estável mudou para ativo (botão pressionado), alterna o LED.
    if (stableState) 
    {
      // Alterna o estado do LED correspondente ao botão pressionado.
      digitalWrite(led, !digitalRead(led));
    }
  }
  // Atualiza o último estado lido do botão para a próxima iteração.
  lastState = reading;
}

// Mantém a conexão Wi‑Fi ativa e tenta reconectar quando necessário.
void maintainWiFi() 
{
  // Variável estática para armazenar o timestamp da última tentativa de reconexão.
  static unsigned long lastAttempt = 0;
  // Se já estiver conectado ou se a última tentativa foi há menos de 5 segundos, não faz nada.
  if (WiFi.status() == WL_CONNECTED || millis() - lastAttempt < 5000UL) 
  {
    return;
  }
  // Atualiza o timestamp da última tentativa de reconexão.
  lastAttempt = millis();
  Serial.println(F("Tentando reconectar ao Wi-Fi..."));
  // Desconecta e reconecta para garantir que o Wi‑Fi seja reestabelecido.
  WiFi.disconnect();
  // Reconecta usando as credenciais definidas em config.h.
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// Inicializa a placa, configura saídas, Wi‑Fi e rotas HTTP do servidor web.
void setup() 
{
  Serial.begin(115200);
  // Aguarda a inicialização da porta serial para exibir mensagens de debug.
  for (size_t i = 0; i < MASTER_DEVICE_COUNT; ++i) 
  {
    // Configura os GPIOs do mestre como saída e inicializa em LOW.
    pinMode(MASTER_DEVICES[i].pin, OUTPUT);
  }

  // Os GPIO 12 e 14 também funcionam como sensores touch (T5 e T6).
  // Não usamos INPUT_PULLUP, porque a leitura capacitiva do touch exige o
  // comportamento do próprio periférico e não do pino digital convencional.
  pinMode(button12, INPUT);
  pinMode(button14, INPUT);
  // Inicializa os vetores de estado dos módulos escravos.
  slaveStates.resize(SLAVE_MODULE_COUNT);
  // Cada módulo escravo tem um estado para cada dispositivo da sua configuração.
  for (size_t i = 0; i < SLAVE_MODULE_COUNT; ++i) 
  {
    slaveStates[i].assign(SLAVE_MODULES[i].devices.size(), 0);
  }
  // Inicializa os vetores de timestamps e flags de comunicação dos módulos escravos.
  slaveLastCommunication.assign(SLAVE_MODULE_COUNT, 0);
  // Inicializa o vetor de flags de relatório dos módulos escravos.
  slaveHasReported.assign(SLAVE_MODULE_COUNT, false);

  // Configura o Wi‑Fi em modo STA (estação) e define IP fixo para o mestre.
  WiFi.mode(WIFI_STA);
  if (!WiFi.config(masterIp, gateway, subnet)) 
  {
    Serial.println(F("Erro ao configurar o IP fixo do mestre."));
  }
  // Conecta ao Wi‑Fi usando as credenciais definidas em config.h.
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  // Rotas para o painel web, CSS, JS e API de controle.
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
  server.onNotFound([]() 
  {
    //
    if (!requireAuthentication()) return;
    sendError(404, "Rota não encontrada.");
  }
);

  // Inicia o servidor web e exibe mensagem no console.
  server.begin();
  Serial.println(F("Servidor web inicializado."));
}

// Loop principal do firmware: atende requisições, mantém Wi‑Fi e processa botões físicos.
void loop() 
{
  // Atende as requisições HTTP do painel web.
  server.handleClient();
  // Mantém a conexão Wi‑Fi ativa e reconecta quando necessário.
  maintainWiFi();
  // Os sensores touch 12 e 14 alternam as saídas correspondentes configuradas em devices.h.
  // O debounce é feito em software, com um tempo mínimo entre leituras válidas.
  // A função processButton alterna o estado do LED correspondente quando o toque é detectado.
  //Processa os botões touch com debounce e alterna os LEDs correspondentes.
  //processButton(pino do botão, pino do LED, última leitura do botão, estado estável do botão, última leitura com debounce);
  processButton(button12, 25, lastButton12, stableButton12, lastDebounce12);
  processButton(button14, 26, lastButton14, stableButton14, lastDebounce14);
}
