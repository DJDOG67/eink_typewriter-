#pragma once
#include <string>

#include "fw_config.hpp"

namespace eink::fw {

// 날짜가 바뀌면 true → 호출한 쪽이 Device::resetTrip(). 시계가 없거나 날짜가 이상하면 아무것도 안 함.
class DayRollover {
 public:
  bool check(const std::string& today, HwState& st);
  static bool validDate(const std::string& d);
};

}  // namespace eink::fw
