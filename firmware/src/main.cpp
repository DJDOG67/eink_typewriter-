// 전자잉크 타자기 펌웨어 진입점 (뼈대). 실제 연결은 Task 8에서 채운다.
#include <Arduino.h>

#include "core/manuscript.hpp"
#include "fw_config.hpp"

void setup() {
  Serial.begin(115200);
  eink::Manuscript m;
  const eink::fw::FwConfig cfg = eink::fw::parseFwConfig("");
  Serial.printf("eink typewriter boot, goal=%d, text=%u\n", cfg.dailyGoal,
                static_cast<unsigned>(m.toFileText().size()));
}

void loop() { delay(1000); }
