#pragma once

#include <Arduino.h>

const char WEB_SCRIPT[] PROGMEM = R"rawliteral(
const feedback = document.getElementById('feedback');

function showFeedback(message, isError = false) {
  feedback.textContent = message;
  feedback.classList.toggle('error', isError);
}

function setDeviceState(prefix, pin, value) {
  const state = document.getElementById(`state_${prefix}${pin}`);
  if (state) state.textContent = value ? 'Ligado' : 'Desligado';
}

async function updateStatus() {
  try {
    const response = await fetch('/api/status', { cache: 'no-store' });
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    const data = await response.json();

    document.querySelectorAll('.module-card').forEach(card => {
      const id = card.dataset.module;
      const online = data[`c${id}`] === 1;
      const badge = document.getElementById(`module_status_${id}`);
      badge.textContent = online ? 'ONLINE' : 'OFFLINE';
      badge.classList.toggle('online', online);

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

    document.querySelectorAll('.master-control').forEach(input => {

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

function toggleMaster(pin, input) {
  const desiredState = input.checked;
  sendCommand('/api/master/toggle', input, {
    pino: pin,
    status: desiredState ? 1 : 0
  }, !desiredState, 'm');
}

function toggleSlave(id, pin, input) {
  const desiredState = input.checked;
  sendCommand('/api/slave/toggle', input, {
    esp: id,
    pino: pin
  }, !desiredState, `e${id}_p`);
}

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
