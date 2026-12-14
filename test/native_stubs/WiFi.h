#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>

class IPAddress {
 public:
  IPAddress(uint8_t first, uint8_t second, uint8_t third, uint8_t fourth)
      : octets_{first, second, third, fourth} {}

  uint8_t operator[](size_t index) const { return octets_[index]; }

  String toString() const {
    String result;
    result += static_cast<unsigned>(octets_[0]);
    result += '.';
    result += static_cast<unsigned>(octets_[1]);
    result += '.';
    result += static_cast<unsigned>(octets_[2]);
    result += '.';
    result += static_cast<unsigned>(octets_[3]);
    return result;
  }

 private:
  uint8_t octets_[4];
};
