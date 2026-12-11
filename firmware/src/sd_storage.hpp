#pragma once
#include <FS.h>

#include <string>

#include "glyph_font.hpp"
#include "hal/hal.hpp"

// hal::Storage 구현 — SD 카드
//   /manuscripts/YYYY-MM-DD/draft-NN.txt, /state.json
class SdStorage : public eink::hal::Storage {
 public:
  explicit SdStorage(fs::FS& fs) : fs_(fs) {}
  int saveVersion(const std::string& date, const std::string& text) override;
  std::optional<std::string> loadLatest() override;
  std::optional<std::string> loadState() override;
  void saveState(const std::string& json) override;

 private:
  fs::FS& fs_;
};

// 파일 읽기/쓰기 도우미 (임시 파일 → 이름 바꾸기)
bool sdReadAll(fs::FS& fs, const char* path, std::string* out);
bool sdWriteAtomic(fs::FS& fs, const std::string& path, const std::string& data);

// font.bin 을 SD에서 바로 읽는 ByteSource
class SdFileSource : public eink::fw::ByteSource {
 public:
  bool open(fs::FS& fs, const char* path);
  bool readAt(uint32_t off, uint8_t* dst, size_t n) override;
  uint32_t size() override { return size_; }

 private:
  fs::File f_;
  uint32_t size_ = 0;
};
