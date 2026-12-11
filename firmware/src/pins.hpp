#pragma once
// 핀 배정 — docs/hardware/pinout.md 와 설계 6장
namespace pins {
constexpr int kSck = 12, kMosi = 11, kMiso = 13;
constexpr int kEpdCs = 10, kEpdHrdy = 9, kEpdRst = 8;
constexpr int kSdCs = 14;
constexpr int kSda = 4, kScl = 5;
constexpr int kLever = 7, kSelA = 1, kSelB = 2, kCover = 18;
constexpr int kBell = 15, kTrip = 16, kOdo = 17;
}  // namespace pins
