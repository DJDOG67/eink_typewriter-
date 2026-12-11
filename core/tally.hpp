#pragma once
#include <vector>

namespace eink {

enum class BellTone { Tick, Ding, DingDing };

// 원고지 매수와 벨 위계. 숫자는 기계식 카운터처럼 늘기만 한다.
class Tally {
 public:
  Tally(int dailyGoal, int trip, int odo);

  // 현재 레이아웃의 장 수와 줄 수 누계를 받아, 새로 생긴 줄·장에 대한 벨을 돌려준다.
  std::vector<BellTone> update(int pageCount, int totalRows);

  // 기존 원고를 불러왔을 때 기준선을 맞춘다 (소리 없음).
  void setBaseline(int pageCount, int totalRows);

  void resetTrip() { trip_ = 0; }
  int trip() const { return trip_; }
  int odo() const { return odo_; }

 private:
  int goal_;
  int trip_;
  int odo_;
  int maxPages_ = 1;
  int maxRows_ = 0;
};

}  // namespace eink
