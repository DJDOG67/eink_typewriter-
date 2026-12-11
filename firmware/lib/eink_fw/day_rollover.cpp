#include "day_rollover.hpp"

namespace eink::fw {

bool DayRollover::validDate(const std::string& d) {
  if (d.size() != 10 || d[4] != '-' || d[7] != '-') return false;
  for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
    if (d[static_cast<size_t>(i)] < '0' || d[static_cast<size_t>(i)] > '9') return false;
  const int y = std::stoi(d.substr(0, 4)), m = std::stoi(d.substr(5, 2)), day = std::stoi(d.substr(8, 2));
  return y >= 2024 && y <= 2099 && m >= 1 && m <= 12 && day >= 1 && day <= 31;
}

bool DayRollover::check(const std::string& today, HwState& st) {
  if (!validDate(today)) return false;
  if (st.lastDate.empty()) {
    st.lastDate = today;
    return false;
  }
  if (st.lastDate == today) return false;
  st.lastDate = today;
  return true;
}

}  // namespace eink::fw
