#include "arduino_buses.hpp"

void ArduinoSpiBus::select(bool on) {
  if (on) {
    spi_.beginTransaction(SPISettings(12000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs_, LOW);
  } else {
    digitalWrite(cs_, HIGH);
    spi_.endTransaction();
  }
}

bool ArduinoSpiBus::waitReady(uint32_t timeoutMs) {
  const uint32_t start = millis();
  while (digitalRead(hrdy_) == LOW) {
    if (millis() - start >= timeoutMs) return false;
    yield();
  }
  return true;
}

void ArduinoSpiBus::reset() {
  digitalWrite(rst_, LOW);
  delay(20);
  digitalWrite(rst_, HIGH);
  delay(100);
}

bool ArduinoI2cBus::write(uint8_t addr, const uint8_t* d, size_t n) {
  std::lock_guard<std::mutex> g(m_);
  w_.beginTransmission(addr);
  w_.write(d, n);
  return w_.endTransmission() == 0;
}

bool ArduinoI2cBus::read(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) {
  std::lock_guard<std::mutex> g(m_);
  w_.beginTransmission(addr);
  w_.write(reg);
  if (w_.endTransmission(false) != 0) return false;
  if (w_.requestFrom(static_cast<int>(addr), static_cast<int>(n)) != static_cast<int>(n)) return false;
  for (size_t i = 0; i < n; ++i) out[i] = static_cast<uint8_t>(w_.read());
  return true;
}
