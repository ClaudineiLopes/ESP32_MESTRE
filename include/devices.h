#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <vector>


// Estrutura que define um dispositivo do sistema.
// Cada item contém o GPIO associado, o cômodo e o nome que aparece no painel.
enum class DeviceMode : uint8_t { Toggle, Pulse };
struct DeviceConfig {
  uint8_t pin;
  const char *room;
  const char *name;
  DeviceMode mode;
  uint32_t pulseMs;
};

// Estrutura que representa um módulo escravo e os dispositivos que ele controla.
struct SlaveConfig {uint8_t id;IPAddress ip;std::vector<DeviceConfig> devices;};

// Dispositivos ligados diretamente ao ESP32 mestre.
// Esses itens formam o bloco "Módulo mestre" no painel web.
// Cada dispositivo tem um pino GPIO, um cômodo e um nome descritivo.
const DeviceConfig MASTER_DEVICES[] = 
{
    {2, "Sala", "Iluminação", DeviceMode::Toggle, 0},
    {4, "Sala", "Televisão", DeviceMode::Toggle, 0},
    {5, "Sala", "Ar-condicionado", DeviceMode::Toggle, 0},
    {18, "Sala", "Ventilador", DeviceMode::Toggle, 0},
    {19, "Sala", "Tomada 1", DeviceMode::Toggle, 0},
    {25, "Sala", "Tomada 2", DeviceMode::Toggle, 0},
    {26, "Sala", "Tomada 3", DeviceMode::Toggle, 0},
};

//sizeof(MASTER_DEVICES) retorna o tamanho, em bytes, de todo o array.
//sizeof(MASTER_DEVICES[0]) retorna o tamanho, em bytes, de um elemento.
//A divisão resulta na quantidade de elementos do array.  
//Em devices.h,MASTER_DEVICES tem atualmente 7 dispositivos.
//constexpr permite usar essa quantidade como constante conhecida pelo compilador, 
//por exemplo nos for que percorrem os dispositivos. 
//Essa técnica funciona enquanto MASTER_DEVICES for um array; 
//se fosse um ponteiro, sizeof não contaria os elementos
constexpr size_t MASTER_DEVICE_COUNT = sizeof(MASTER_DEVICES) / sizeof(MASTER_DEVICES[0]);

// Lista de módulos escravos ativos na rede.
// Cada módulo possui sua própria lista de dispositivos.

//struct DeviceConfig {
  //uint8_t pin;
  //const char *room;
  //const char *name;
  //DeviceMode mode;
  //uint32_t pulseMs;
//};
//struct SlaveConfig {uint8_t id;IPAddress ip;std::vector<DeviceConfig> 
//devices;};
const std::vector<SlaveConfig> SLAVE_MODULES = 
{
    {101, IPAddress(192, 168, 1, 101), {
        {2, "Aciona", "Portão", DeviceMode::Pulse, 1000},
        //{4, "Portão", "Fecha", DeviceMode::Pulse, 1000},
        //{5, "Sala", "Televisão", DeviceMode::Toggle, 0},
    }},
    //{102, IPAddress(192, 168, 1, 102), {
        //{5, "Quarto", "Iluminação", DeviceMode::Toggle, 0},
        //{6, "Garagem", "Iluminação", DeviceMode::Toggle, 0},
    //}},
};
const size_t SLAVE_MODULE_COUNT = SLAVE_MODULES.size();

