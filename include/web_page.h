#pragma once
#include <Arduino.h>
#include <stdio.h>
#include "devices.h"

inline String escapeHtml(const char *value) //
{
  String escaped; //
  if (value == nullptr) 
  {
    return escaped;
  }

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

inline void appendDeviceRow(String &html, const DeviceConfig &device, bool isSlave, uint8_t slaveId)
{
  char pin[4];
  char module[4];
  char controlId[24];
  char stateId[24];
  snprintf(pin, sizeof(pin), "%u", static_cast<unsigned>(device.pin));
  snprintf(module, sizeof(module), "%u", static_cast<unsigned>(slaveId));
  
  if (isSlave) 
  {
    snprintf(controlId, sizeof(controlId), "control_e%s_p%s", module, pin);
    snprintf(stateId, sizeof(stateId), "state_e%s_p%s", module, pin);
  } else 
  {
    snprintf(controlId, sizeof(controlId), "control_m%s", pin);
    snprintf(stateId, sizeof(stateId), "state_m%s", pin);
  }
  
  String ariaLabel;
  ariaLabel.reserve(64);
  ariaLabel += device.room;
  ariaLabel += F(": ");
  ariaLabel += device.name;
  ariaLabel += F(", GPIO ");
  ariaLabel += pin;

  html += F("<div class=\"device-row\"><div class=\"device-meta\"><span class=\"room\">");//
  html += escapeHtml(device.room);
  html += F("</span><span class=\"device-name\">");
  html += escapeHtml(device.name);
  html += F("</span><span class=\"device-pin\">");
  html += F("<span class=\"pin\">GPIO ");
  html += pin;
  html += F("</span></span></div><div class=\"device-control\"><span class=\"state\" id=\"");
  html += stateId;
  html += F("\" aria-live=\"polite\">");
  html += isSlave ? F("Indisponível") : F("Desligado");
  html += F("</span>");
  if (isSlave && device.mode == DeviceMode::Pulse) {
    html += F("<button id=\"");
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
    html += controlId; //TESTE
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
  for (size_t module = 0; module < SLAVE_MODULE_COUNT; ++module) {
    const SlaveConfig &slave = SLAVE_MODULES[module];
    html += F("<section class=\"card module-card\" data-module=\"");
    html += static_cast<unsigned>(slave.id);
    html += F("\" aria-labelledby=\"module-heading-");
    html += static_cast<unsigned>(slave.id);
    html += F("\"><header class=\"card-header\"><div><h2 id=\"module-heading-");
    html += static_cast<unsigned>(slave.id);
    html += F("\">Garagem ");
    html += F("</p></div><span class=\"badge\" id=\"module_status_");
    html += static_cast<unsigned>(slave.id);
    html += F("\" role=\"status\">OFFLINE</span></header><div class=\"device-list\">");

    for (size_t device = 0; device < slave.devices.size(); ++device) {
      appendDeviceRow(html, slave.devices[device], true, slave.id);
    }
    html += F("</div></section>");
  }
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
