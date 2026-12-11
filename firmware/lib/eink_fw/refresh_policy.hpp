#pragma once
#include <cstdint>
#include <set>
#include <vector>

#include "framebuffer.hpp"

namespace eink::fw {

enum class Wave { DU, GC16 };

struct RefreshOp {
  Rect area;
  Wave wave = Wave::DU;
  bool full = false;  // 화면 전체 깜빡임 갱신
};

// 무엇을 어떤 방식으로 화면에 반영할지 정한다.
//  - 새 장: 전체 GC16 하나
//  - 글자/커서가 바뀐 칸: DU (같은 줄의 붙은 칸은 하나로)
//  - 커서가 다른 줄로 가면: 이전 줄을 GC16으로 다시 (회색 복원)
//  - 마지막 DU 뒤 idleMs 동안 조용하면: DU가 있었던 줄을 GC16으로 한 번
class RefreshPolicy {
 public:
  explicit RefreshPolicy(int idleMs) : idleMs_(idleMs) {}
  std::vector<RefreshOp> onShow(const Page& prev, const Page& next, CellPos prevCur, CellPos cur, bool pageChanged,
                                uint32_t nowMs);
  std::vector<RefreshOp> onTick(uint32_t nowMs);

 private:
  int idleMs_;
  uint32_t lastDuMs_ = 0;
  std::set<int> duRows_;
};

}  // namespace eink::fw
