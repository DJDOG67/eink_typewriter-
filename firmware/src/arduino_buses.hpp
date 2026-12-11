#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include "buses.hpp"

// IT8951: SPI 모드 0, 쓰기 12MHz. HRDY가 HIGH여야 다음 워드를 보낸다.
class ArduinoSpiBus : public eink::fw::SpiBus {
 public:
  ArduinoSpiBus(SPIClass& spi, int cs, int hrdy, int rst) : spi_(spi), cs_(cs), hrdy_(hrdy), rst_(rst) {}
  void select(bool on) override;
  uint16_t transfer16(uint16_t w) override { return spi_.transfer16(w); }
  bool waitReady(uint32_t timeoutMs) override;
  bool ready() override { return digitalRead(hrdy_) == HIGH; }
  void reset() override;

 private:
  SPIClass& spi_;
  int cs_, hrdy_, rst_;
};

class ArduinoI2cBus : public eink::fw::I2cBus {
 public:
  explicit ArduinoI2cBus(TwoWire& w) : w_(w) {}
  bool write(uint8_t addr, const uint8_t* d, size_t n) override;
  bool read(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) override;

 private:
  TwoWire& w_;
};
