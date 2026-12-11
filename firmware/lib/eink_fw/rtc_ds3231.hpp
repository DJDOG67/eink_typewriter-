#pragma once
#include "buses.hpp"
#include "fw_config.hpp"

namespace eink::fw {

// DS3231 (Wokwi에서는 같은 시간 레지스터를 가진 DS1307) — 주소 0x68
namespace ds3231 {
constexpr uint8_t kAddr = 0x68, kRegSeconds = 0x00, kRegStatus = 0x0F;
}

// 시계가 없거나, 전지가 빠져 시간을 잃었거나(OSF), 값이 이상하면 false
bool rtcRead(I2cBus& bus, DateTime* out);
bool rtcWrite(I2cBus& bus, const DateTime& t);
std::string dateString(const DateTime& t);  // "YYYY-MM-DD"

}  // namespace eink::fw
