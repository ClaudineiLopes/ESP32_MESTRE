#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <vector>

enum class DeviceMode : uint8_t { Toggle, Pulse };
struct DeviceConfig {
  uint8_t pin;
  const char *room;
  const char *name;
  DeviceMode mode;
  uint32_t pulseMs;
};

struct SlaveConfig {uint8_t id;IPAddress ip;std::vector<DeviceConfig> devices;};

const DeviceConfig MASTER_DEVICES[] = 
{
    {2, "Sala", "Iluminação", DeviceMode::Toggle, 0},
    {4, "Sala", "Televisão", DeviceMode::Toggle, 0},
    {18, "Sala", "Ventilador", DeviceMode::Toggle, 0},
};

constexpr size_t MASTER_DEVICE_COUNT = sizeof(MASTER_DEVICES) / sizeof(MASTER_DEVICES[0]);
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

