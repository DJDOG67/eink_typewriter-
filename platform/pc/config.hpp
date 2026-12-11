#pragma once
#include <string>

namespace eink::pc {

struct PcConfig {
  int dailyGoal = 10;
  int partialRefreshMs = 120;
  float scale = 0.5f;
  bool deviceWindowDocked = false;
};

// key=value 줄. 파일이 없거나 값이 깨졌으면 그 값만 기본값.
PcConfig parseConfig(const std::string& text);
PcConfig loadConfig(const std::string& path);

struct WindowPos {
  bool hasManuscript = false, hasDevice = false;
  int mx = 0, my = 0, dx = 0, dy = 0;
};
WindowPos loadWindowPos(const std::string& path);
void saveWindowPos(const std::string& path, const WindowPos& p);

std::string readFile(const std::string& utf8Path, bool* ok = nullptr);
bool writeFile(const std::string& utf8Path, const std::string& data);

}  // namespace eink::pc
