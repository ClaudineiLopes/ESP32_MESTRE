#pragma once

#include <Arduino.h>

// Script JavaScript embutido no firmware para controlar a interface do painel.
// Este bloco sincroniza o status do ESP32 com o navegador e envia comandos de
// liga/desliga para o mestre e para os módulos escravos.
const char WEB_SCRIPT[] PROGMEM = R"rawliteral(
const feedback = document.getElementById('feedback');

// Exibe uma mensagem no campo de feedback da interface.
// Se isError for true, aplica a classe CSS 'error' para destacar a mensagem.

function showFeedback(message, isError = false) {
  feedback.textContent = message;
  feedback.classList.toggle('error', isError);
}

// Atualiza o texto textual do estado de um dispositivo na tela.
// prefix: 'm' para mestre, 'e{id}_p' para escravo com ID {id} e pino {pin}.
// pin: número do GPIO do dispositivo.
// value: true para ligado, false para desligado.
// Exemplo: setDeviceState('m', 2, true) atualiza o estado do mestre no GPIO 2 para "Ligado".
// Exemplo: setDeviceState('e101_p', 4, false) atualiza o estado do escravo com ID 101 no GPIO 4 para "Desligado".
// O prefixo é usado para diferenciar os IDs dos elementos no DOM, garantindo que cada estado seja atualizado corretamente.

function setDeviceState(prefix, pin, value) {
  const state = document.getElementById(`state_${prefix}${pin}`);
  if (state) state.textContent = value ? 'Ligado' : 'Desligado';
}

// Consulta a API do ESP32 e atualiza os estados visuais dos controles.
// A função é chamada periodicamente para manter a interface sincronizada com o estado real do mestre e dos módulos escravos.
async function updateStatus() {
  try {
    const response = await fetch('/api/status', { cache: 'no-store' });
    // Se a resposta não for OK, lança um erro para ser tratado no catch.
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    const data = await response.json();

    //
    document.querySelectorAll('.module-card').forEach(card => {
      const id = card.dataset.module;
      const online = data[`c${id}`] === 1;
      const badge = document.getElementById(`module_status_${id}`);
      badge.textContent = online ? 'ONLINE' : 'OFFLINE';
      badge.classList.toggle('online', online);
      // Atualiza os controles dos dispositivos do módulo escravo com base no estado de conexão e nos dados recebidos da API.
      card.querySelectorAll('.slave-control').forEach(input => {
        input.dataset.online = online ? 'true' : 'false';
        const isPulse = input.classList.contains('slave-pulse-control');
        const active = data[`e${id}_p${input.dataset.pin}`] === 1;
        input.dataset.active = active ? 'true' : 'false';
        input.disabled = !online || input.dataset.busy === 'true' ||
          (isPulse && active);
        if (!online) {
          if (!isPulse) input.checked = false;
          document.getElementById(`state_e${id}_p${input.dataset.pin}`).textContent = 'Indisponível';
        } else if (input.dataset.busy !== 'true') {
          if (!isPulse) input.checked = active;
          setDeviceState(`e${id}_p`, input.dataset.pin, active);
        }
      });
    });
    // Atualiza os controles dos dispositivos do mestre com base nos dados recebidos da API.
    document.querySelectorAll('.master-control').forEach(input => {
      // Se o switch não estiver ocupado, atualiza o estado do switch e o texto correspondente.
      if (input.dataset.busy !== 'true') {
        input.checked = data[`m${input.dataset.pin}`] === 1;
        setDeviceState('m', input.dataset.pin, input.checked);
      }
    });
  } catch (error) {
    console.error('Falha ao atualizar o estado do painel:', error);
    showFeedback('Não foi possível atualizar o painel. Verifique a conexão com o mestre.', true);
  } finally {
    window.setTimeout(updateStatus, 1500);
  }
}

// Envia uma ação de controle para a API do mestre/escravo e trata sucesso/erro.
async function sendCommand(url, input, body, previousState, devicePrefix) {
  input.disabled = true;
  input.dataset.busy = 'true';
  try {
    const response = await fetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded;charset=UTF-8' },
      body: new URLSearchParams(body)
    });
    if (!response.ok) {
      const details = await response.text();
      throw new Error(details || `HTTP ${response.status}`);
    }
    showFeedback('Comando enviado com sucesso.');
    setDeviceState(devicePrefix, input.dataset.pin, input.checked);
  } catch (error) {
    input.checked = previousState;
    setDeviceState(devicePrefix, input.dataset.pin, previousState);
    console.error('Falha ao enviar comando:', error);
    showFeedback(`Não foi possível executar o comando: ${error.message}`, true);
  } finally {
    delete input.dataset.busy;
    input.disabled = input.classList.contains('slave-control') &&
      (input.dataset.online !== 'true' ||
       (input.classList.contains('slave-pulse-control') &&
        input.dataset.active === 'true'));
  }
}

// Envia comando para alterar um dispositivo local do mestre.
function toggleMaster(pin, input) {
  const desiredState = input.checked;
  sendCommand('/api/master/toggle', input, {
    pino: pin,
    status: desiredState ? 1 : 0
  }, !desiredState, 'm');
}

// Envia comando para alterar um dispositivo remoto do módulo escravo.
function toggleSlave(id, pin, input) {
  const desiredState = input.checked;
  sendCommand('/api/slave/toggle', input, {
    esp: id,
    pino: pin
  }, !desiredState, `e${id}_p`);
}

// Aciona uma saída configurada como pulso sem tratá-la como um switch.
async function pulseSlave(id, pin, button) {
  button.disabled = true;
  button.dataset.busy = 'true';
  try {
    const response = await fetch('/api/slave/pulse', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded;charset=UTF-8' },
      body: new URLSearchParams({ esp: id, pino: pin })
    });
    if (!response.ok) {
      const details = await response.text();
      throw new Error(details || `HTTP ${response.status}`);
    }
    button.dataset.active = 'true';
    setDeviceState(`e${id}_p`, pin, true);
    showFeedback('Pulso acionado; aguardando o desligamento automático.');
  } catch (error) {
    console.error('Falha ao acionar pulso:', error);
    showFeedback(`Não foi possível acionar o pulso: ${error.message}`, true);
  } finally {
    delete button.dataset.busy;
    button.disabled = button.dataset.online !== 'true' ||
      button.dataset.active === 'true';
  }
}

window.addEventListener('load', updateStatus);
)rawliteral";
