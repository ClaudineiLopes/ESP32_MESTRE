#pragma once
#include <Arduino.h>
#include <stdio.h>
#include "devices.h"

// Escapa caracteres HTML para evitar quebrar a página ao incluir nomes e cômodos
// vindos de configurações ou dados do módulo.
// Retorna uma String com os caracteres escapados, como &lt; para < e &gt; para >.
inline String escapeHtml(const char *value) 
{
  String escaped;
  if (value == nullptr) 
  {
    return escaped;
  }
  // Reserva espaço suficiente para a String escapada, evitando realocações desnecessárias.
  for (const char *cursor = value; *cursor != '\0'; ++cursor) 
  {
    switch (*cursor) {
      case '&': escaped += F("&amp;"); break;
      case '<': escaped += F("&lt;"); break;
      case '>': escaped += F("&gt;"); break;
      case '"': escaped += F("&quot;"); break;
      case '\'': escaped += F("&#39;"); break;
      default: escaped += *cursor; break;
    }
  }
  return escaped;
}

// Cria a linha visual de um dispositivo no painel.
// O parâmetro isSlave diferencia controles do módulo mestre e do escravo,
// incluindo IDs diferentes e estado inicial "Indisponível" para módulos offline.
inline void appendDeviceRow(String &html, const DeviceConfig &device, bool isSlave, uint8_t slaveId) 
{
  char pin[4];
  char module[4];
  char controlId[24];
  char stateId[24];
  // Garante que os IDs e pinos sejam convertidos para strings corretamente, evitando problemas de formatação.
  snprintf(pin, sizeof(pin), "%u", static_cast<unsigned>(device.pin));
  // Converte o ID do módulo escravo para string, se aplicável.
  snprintf(module, sizeof(module), "%u", static_cast<unsigned>(slaveId));
  
  if (isSlave) 
  {
    // Gera o ID do controle para o dispositivo escravo, garantindo que seja único e consistente.
    snprintf(controlId, sizeof(controlId), "control_e%s_p%s", module, pin);
    // Gera o ID do estado para o dispositivo escravo, garantindo que seja único e consistente.
    snprintf(stateId, sizeof(stateId), "state_e%s_p%s", module, pin);
  } else 
  {
    // Gera o ID do controle para o dispositivo mestre, garantindo que seja único e consistente.
    snprintf(controlId, sizeof(controlId), "control_m%s", pin);
    // Gera o ID do estado para o dispositivo mestre, garantindo que seja único e consistente.
    snprintf(stateId, sizeof(stateId), "state_m%s", pin);
  }
  //
  String ariaLabel;
  ariaLabel.reserve(64);
  ariaLabel += device.room;
  ariaLabel += F(": ");
  ariaLabel += device.name;
  ariaLabel += F(", GPIO ");
  ariaLabel += pin;
  //
  html += F("<div class=\"device-row\"><div class=\"device-meta\"><span class=\"room\">");
  html += escapeHtml(device.room);
  html += F("</span><span class=\"device-name\">");
  html += escapeHtml(device.name);
  html += F("<span class=\"pin\">GPIO ");
  html += pin;
  html += F("</span></span></div><div class=\"device-control\"><span class=\"state\" id=\"");
  html += stateId;
  html += F("\" aria-live=\"polite\">");
  html += isSlave ? F("Indisponível") : F("Desligado");
  html += F("</span>");
  if (isSlave && device.mode == DeviceMode::Pulse) {
    html += F("<button id=\"");
    html += controlId;
    html += F("\" type=\"button\" class=\"pulse-button slave-control slave-pulse-control\" data-pin=\"");
    html += pin;
    html += F("\" data-module=\"");
    html += module;
    html += F("\" data-online=\"false\" data-active=\"false\" disabled aria-label=\"");
    html += escapeHtml(ariaLabel.c_str());
    html += F(", acionar pulso\" title=\"Pulso de ");
    html += device.pulseMs;
    html += F(" ms\" onclick=\"pulseSlave(");
    html += module;
    html += ',';
    html += pin;
    html += F(", this)\">Acionar pulso</button></div></div>");
  } else {
    html += F("<label class=\"switch\"><input id=\"");
    html += controlId;
    html += F("\" type=\"checkbox\" data-pin=\"");
    html += pin;
    html += F("\" aria-label=\"");
    html += escapeHtml(ariaLabel.c_str());
    if (isSlave) {
      html += F("\" class=\"slave-control\" data-module=\"");
      html += module;
      html += F("\" data-online=\"false\" disabled onchange=\"toggleSlave(");
      html += module;
      html += ',';
      html += pin;
      html += F(", this)\"><span class=\"slider\" aria-hidden=\"true\"></span></label></div></div>");
    } else {
      html += F("\" class=\"master-control\" onchange=\"toggleMaster(");
      html += pin;
      html += F(", this)\"><span class=\"slider\" aria-hidden=\"true\"></span></label></div></div>");
    }
  }
}

// Monta o HTML completo do painel.
// Ele renderiza o módulo mestre, os módulos escravos e cada switch de controle
// com estado inicial e identificadores usados pelo JavaScript para atualizar o painel.
inline String buildDashboardHtml() {
  String html;
  size_t slaveDeviceCount = 0;
  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) {
    slaveDeviceCount += SLAVE_MODULES[module].devices.size();
  }
  html.reserve(5000 + (MASTER_DEVICE_COUNT + slaveDeviceCount) * 320);

  html += F(R"rawliteral(
<!doctype html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#f3f5f8">
  <title>Painel de automação residencial</title>
  <link rel="icon" type="image/svg+xml" href="https://cdn-icons-png.flaticon.com/128/3917/3917032.png"> 
  <link rel="stylesheet" href="https://cdn.jsdelivr.net/npm/bootstrap-icons@1.13.1/font/bootstrap-icons.min.css">
  <link rel="stylesheet" href="https://cdn.jsdelivr.net/npm/bootstrap@5.3.8/dist/css/bootstrap.min.css">
  <link rel="stylesheet" href="/style.css">
</head>
<body>
  <main class="page">
    <header class="page-header">
      <p class="eyebrow">🏠Automação residencial</p>
      <h1>Rua Votocel, 6 - TM</h1>
    </header>
    <p id="feedback" class="feedback" role="status" aria-live="polite"></p>
    <section class="card" aria-labelledby="master-heading">
      <header class="card-header">
        <div><h2 id="master-heading">Módulo mestre</h2><p class="module-ip">Controles locais</p></div>
        <span class="badge online">LOCAL</span>
      </header>
      <div class="device-list">
)rawliteral");

  for (size_t i = 0; i < MASTER_DEVICE_COUNT; ++i) {
    appendDeviceRow(html, MASTER_DEVICES[i], false, 0);
  }

  html += F("</div></section>");
  // Renderiza cada módulo escravo com seus dispositivos, estado inicial e identificadores únicos.
  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) {
    const SlaveConfig &slave = SLAVE_MODULES[module];
    // Cria a seção do módulo escravo com cabeçalho, estado inicial OFFLINE e lista de dispositivos.
    html += F("<section class=\"card module-card\" data-module=\"");
    // Adiciona o ID do módulo escravo à seção para referência no JavaScript.
    html += static_cast<unsigned>(slave.id);
    // Adiciona o atributo aria-labelledby para associar o cabeçalho do módulo ao conteúdo da seção.
    html += F("\" aria-labelledby=\"module-heading-");
    // Fecha a tag de abertura da seção do módulo escravo.
    html += static_cast<unsigned>(slave.id);
    // Adiciona o ID do cabeçalho do módulo escravo para referência no atributo aria-labelledby.
    html += F("\"><header class=\"card-header\"><div><h2 id=\"module-heading-");
    // Adiciona o endereço IP do módulo escravo ao cabeçalho da seção.  
    html += static_cast<unsigned>(slave.id);
    // Adiciona o endereço IP do módulo escravo ao cabeçalho da seção.
    html += F("\">Garagem ");
    // Adiciona o ID do módulo escravo ao cabeçalho da seção.
    //html += static_cast<unsigned>(slave.id);

    // Adiciona o endereço IP do módulo escravo ao cabeçalho da seção.
    //html += F("</h2><p class=\"module-ip\">");
    //html += slave.ip.toString();

    // Adiciona o ID do módulo escravo ao atributo id do span que exibe o estado do módulo.
    html += F("</p></div><span class=\"badge\" id=\"module_status_");
    html += static_cast<unsigned>(slave.id);
    html += F("\" role=\"status\">OFFLINE</span></header><div class=\"device-list\">");
    
    for (size_t device = 0; device < slave.devices.size(); ++device) {
      appendDeviceRow(html, slave.devices[device], true, slave.id);
    }
    html += F("</div></section>");
  }
  // Adiciona o rodapé com informações de copyright e link para contato via WhatsApp.
  html += F(R"rawliteral(

    <footer class="footer">
    <div class="footer-content">
        <!-- Lado Esquerdo -->
        <small class="footer-text">&copy; 2025 CAL Company, Inc</small>
        
        <!-- Lado Direito -->
        <div class="footer-links">
            <small class="footer-text">Contato: </small>
            <a class="footer-link" href="https://wa.me" aria-label="WhatsApp" target="_blank"><i class="bi bi-whatsapp"></i></a>
        </div>
    </div>
</footer>

  
  </main>
  <script src="/app.js" defer></script>
  <script src="https://cdn.jsdelivr.net/npm/bootstrap@5.3.8/dist/js/bootstrap.bundle.min.js" integrity="sha384-FKyoEForCGlyvwx9Hj09JcYn3nv7wiPVlz7YYwJrWVcXK/BmnVDxM+D2scQbITxI" crossorigin="anonymous"></script>
</body>
</html>)rawliteral");
  return html;
}
