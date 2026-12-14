#pragma once

#include <stddef.h>
#include <stdint.h>

inline bool isEsp32OutputCapableGpio(uint8_t pin) {
  return pin <= 33 && (pin < 6 || pin > 11);
}

inline bool isValidSlaveId(uint8_t id, uint8_t ipLastOctet) {
  return id != 0 && id != 255 && id == ipLastOctet;
}

template <typename DeviceRange>
bool hasValidUniqueOutputPins(const DeviceRange &devices, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (!isEsp32OutputCapableGpio(devices[i].pin)) {
      return false;
    }
    for (size_t previous = 0; previous < i; ++previous) {
      if (devices[i].pin == devices[previous].pin) {
        return false;
      }
    }
  }
  return true;
}

template <typename ModuleRange>
bool hasUniqueSlaveIds(const ModuleRange &modules, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    for (size_t previous = 0; previous < i; ++previous) {
      if (modules[i].id == modules[previous].id) {
        return false;
      }
    }
  }
  return true;
}
