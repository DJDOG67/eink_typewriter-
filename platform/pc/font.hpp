#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace eink::pc {

struct Glyph {
  int width = 0, height = 0;
  int xoff = 0, yoff = 0;  // 기준선 기준 왼쪽 위 오프셋
  float advance = 0;
  std::vector<uint8_t> alpha;  // width*height 알파 비트맵
};

// stb_truetype 래퍼. 글리프를 크기별로 캐시한다.
class Font {
 public:
  Font();
  ~Font();
  bool load(const std::string& path);
  const Glyph& glyph(char32_t cp, int pixelHeight);
  int ascent(int pixelHeight) const;

 private:
  std::vector<unsigned char> data_;
  void* info_ = nullptr;  // stbtt_fontinfo*
  std::map<std::pair<char32_t, int>, Glyph> cache_;
};

}  // namespace eink::pc
