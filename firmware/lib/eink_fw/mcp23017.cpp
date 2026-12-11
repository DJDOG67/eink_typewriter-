#include "mcp23017.hpp"

namespace eink::fw {

using namespace mcp;

bool Mcp23017Matrix::reg(uint8_t addr, uint8_t r, uint8_t a, int n, uint8_t b) {
  const uint8_t d[3] = {r, a, b};
  return bus_.write(addr, d, static_cast<size_t>(n + 1));
}

bool Mcp23017Matrix::begin() {
  return reg(col_, kIodirA, 0xFF, 2, 0xFF) &&   // 열 14핀 입력
         reg(col_, kGppuA, 0xFF, 2, 0xFF) &&    // 풀업
         reg(row_, kOlatA, 0xFF) &&             // 행은 HIGH에서 시작
         reg(row_, kIodirA, 0xE0, 2, 0xFF) &&   // GPA0~4 출력, 나머지 입력
         reg(row_, kGppuA, 0xE0, 2, 0xFF);      // 남는 핀은 풀업
}

bool Mcp23017Matrix::scan(uint16_t rowsOut[kMatrixRows]) {
  bool ok = true;
  for (int r = 0; r < kMatrixRows && ok; ++r) {
    ok = reg(row_, kOlatA, static_cast<uint8_t>(0xFF & ~(1u << r)));
    uint8_t ab[2] = {0xFF, 0xFF};
    ok = ok && bus_.read(col_, kGpioA, ab, 2);
    // 열 1~7 = GPA0~6, 열 8~14 = GPB0~6. GPA7·GPB7은 요즘 MCP23017에서 입력으로 쓸 수 없다.
    const uint16_t cols = static_cast<uint16_t>((ab[0] & 0x7F) | ((ab[1] & 0x7F) << 7));
    rowsOut[r] = static_cast<uint16_t>(~cols & 0x3FFF);
  }
  ok = reg(row_, kOlatA, 0xFF) && ok;
  return ok;
}

}  // namespace eink::fw
