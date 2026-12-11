#include "core/tally.hpp"

namespace eink {

Tally::Tally(int dailyGoal, int trip, int odo) : goal_(dailyGoal), trip_(trip), odo_(odo) {}

void Tally::setBaseline(int pageCount, int totalRows) {
  maxPages_ = pageCount;
  maxRows_ = totalRows;
}

std::vector<BellTone> Tally::update(int pageCount, int totalRows) {
  std::vector<BellTone> out;
  const bool newPage = pageCount > maxPages_;
  if (newPage) {
    for (int p = maxPages_; p < pageCount; ++p) {
      ++trip_;
      ++odo_;
      out.push_back(trip_ == goal_ ? BellTone::DingDing : BellTone::Ding);
    }
    maxPages_ = pageCount;
  } else if (totalRows > maxRows_) {
    for (int r = maxRows_; r < totalRows; ++r) out.push_back(BellTone::Tick);
  }
  if (totalRows > maxRows_) maxRows_ = totalRows;
  return out;
}

}  // namespace eink
