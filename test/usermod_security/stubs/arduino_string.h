#pragma once
// Arduino String adapter shared by the RPC and lighting integration tests.
#include <cstdlib>
#include <string>
#include <type_traits>

class String {
  std::string value;
public:
  String() = default;
  String(const char* s) : value(s ? s : "") {}
  String(const std::string& s) : value(s) {}
  explicit String(char c) : value(1, c) {}
  template<class T, typename std::enable_if<std::is_arithmetic<T>::value, int>::type = 0>
  explicit String(T n) : value(std::to_string(n)) {}
  const char* c_str() const { return value.c_str(); }
  size_t length() const { return value.size(); }
  char operator[](size_t i) const { return value[i]; }
  bool equals(const String& s) const { return value == s.value; }
  bool operator==(const String& s) const { return equals(s); }
  bool operator!=(const String& s) const { return !equals(s); }
  bool startsWith(const String& s) const { return value.rfind(s.value, 0) == 0; }
  bool endsWith(const String& s) const { return value.size() >= s.length() && value.compare(value.size()-s.length(), s.length(), s.value) == 0; }
  int indexOf(const String& s) const { auto n = value.find(s.value); return n == std::string::npos ? -1 : int(n); }
  String substring(size_t a, size_t b) const { return value.substr(a, b-a); }
  String substring(size_t a) const { return value.substr(a); }
  float toFloat() const { return std::strtof(value.c_str(), nullptr); }
  // Match the Arduino form parser's separator and array suffix replacements.
  void replace(const String& from, const String& to) {
    if (!from.length()) return;
    for (size_t pos = 0; (pos = value.find(from.value, pos)) != std::string::npos; pos += to.length())
      value.replace(pos, from.length(), to.value);
  }
  long toInt() const { return std::strtol(value.c_str(), nullptr, 10); }
  void trim() { auto a=value.find_first_not_of(" \r\n\t"); auto b=value.find_last_not_of(" \r\n\t"); value=a==std::string::npos ? "" : value.substr(a,b-a+1); }
  bool concat(const char* s) { value += s; return true; }
  bool concat(const char* s, size_t len) { value.append(s, len); return true; }
  String& operator+=(const String& s) { value += s.value; return *this; }
  String& operator+=(char c) { value += c; return *this; }
  friend String operator+(String a, const String& b) { return a += b; }
};
class StringSumHelper : public String {};
using __FlashStringHelper = char;
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#define ARDUINOJSON_ENABLE_PROGMEM 0
#include "../../../wled00/src/dependencies/json/ArduinoJson-v6.h"
