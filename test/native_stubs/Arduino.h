#pragma once

#include <sstream>
#include <string>
#include <type_traits>

class String {
 public:
  String() = default;
  String(const char *value) : value_(value == nullptr ? "" : value) {}

  void reserve(size_t size) { value_.reserve(size); }
  const char *c_str() const { return value_.c_str(); }

  String &operator+=(const String &value) {
    value_ += value.value_;
    return *this;
  }

  String &operator+=(const char *value) {
    value_ += value == nullptr ? "" : value;
    return *this;
  }

  String &operator+=(char value) {
    value_ += value;
    return *this;
  }

  template <typename T>
  typename std::enable_if<std::is_integral<T>::value, String &>::type
  operator+=(T value) {
    std::ostringstream stream;
    stream << value;
    value_ += stream.str();
    return *this;
  }

 private:
  std::string value_;
};

#define F(value) value
#define PROGMEM
