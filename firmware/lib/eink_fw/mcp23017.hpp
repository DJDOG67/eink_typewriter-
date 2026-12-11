#pragma once
#include <cstdint>

#include "buses.hpp"

namespace eink::fw {

namespace mcp {
constexpr uint8_t kIodirA = 0x00, kIodirB = 0x01, kGppuA = 0x0C, kGppuB = 0x0D;
constexpr uint8_t kGpioA = 0x12, kGpioB = 0x13, kOlatA = 0x14, kOlatB = 0x15;
}  // namespace mcp

constexpr int kMatrixRows = 5, kMatrixCols = 14;

// 키 매트릭스: 열 칩(GPA0~6, GPB0~6 입력+풀업)과 행 칩(GPA0~4 출력). 다이오드는 열 → 행.
class Mcp23017Matrix {
 public:
  explicit Mcp23017Matrix(I2cBus& bus, uint8_t colAddr = 0x20, uint8_t rowAddr = 0x21)
      : bus_(bus), col_(colAddr), row_(rowAddr) {}
  bool begin();
  // rowsOut[r]의 비트 c = (r, c) 키가 눌림
  bool scan(uint16_t rowsOut[kMatrixRows]);

 private:
  I2cBus& bus_;
  uint8_t col_, row_;
  bool reg(uint8_t addr, uint8_t r, uint8_t a, int n = 1, uint8_t b = 0);
};

}  // namespace eink::fw
