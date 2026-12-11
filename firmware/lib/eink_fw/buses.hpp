#pragma once
#include <cstddef>
#include <cstdint>

// 펌웨어 로직이 하드웨어를 만지는 유일한 길. Arduino 연결부와 테스트용 가짜가 구현한다.
namespace eink::fw {

struct SpiBus {
  virtual ~SpiBus() = default;
  virtual void select(bool on) = 0;                 // CS
  virtual uint16_t transfer16(uint16_t word) = 0;   // 16비트 한 워드 주고받기
  virtual bool waitReady(uint32_t timeoutMs) = 0;   // HRDY HIGH 기다리기
  virtual bool ready() = 0;                         // 지금 HRDY
  virtual void reset() = 0;                         // RST 펄스
  virtual uint32_t nowMs() = 0;                     // 시간 (화면 갱신 기다리기용)
  virtual void sleepMs(uint32_t ms) = 0;
};

struct I2cBus {
  virtual ~I2cBus() = default;
  virtual bool write(uint8_t addr, const uint8_t* data, size_t n) = 0;
  virtual bool read(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) = 0;
};

}  // namespace eink::fw
