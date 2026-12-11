#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <vector>

// font.bin: PC(tools/fontgen)에서 미리 그린 글자 그림.
//   머리: "EKF1", u8 bpp(1|4), u8 크기 수(=2), u8 크기[2](64, 44), u8 ascent[2], u32 글자 수
//   색인: 코드포인트 오름차순 {u32 cp, u32 offset[2]}
//   글리프: {i8 xoff, i8 yoff(기준선 기준), u8 w, u8 h, u8 advance, 픽셀}
//   픽셀: 행 단위. 4bpp는 한 바이트에 두 픽셀(왼쪽이 위 4비트), 1bpp는 MSB가 왼쪽. 값은 잉크 농도(0=없음, 15/1=가득)
// 모든 수는 little-endian.
namespace eink::fw {

constexpr int kSizeFull = 0;  // 64px, 한 칸
constexpr int kSizeHalf = 1;  // 44px, 반 칸

struct GlyphView {
  int xoff = 0, yoff = 0, w = 0, h = 0, advance = 0, bpp = 4;
  const uint8_t* px = nullptr;
  // (x, y)의 잉크 농도 0..15
  int ink(int x, int y) const;
};

struct ByteSource {
  virtual ~ByteSource() = default;
  virtual bool readAt(uint32_t off, uint8_t* dst, size_t n) = 0;
  virtual uint32_t size() = 0;
};

class MemorySource : public ByteSource {
 public:
  MemorySource(const uint8_t* data, size_t n) : data_(data), n_(n) {}
  bool readAt(uint32_t off, uint8_t* dst, size_t n) override;
  uint32_t size() override { return static_cast<uint32_t>(n_); }

 private:
  const uint8_t* data_;
  size_t n_;
};

class GlyphFont {
 public:
  bool open(ByteSource& src);
  bool isOpen() const { return src_ != nullptr; }
  // 없는 글자면 false. out.px는 다음 glyph() 호출 전까지 유효하지 않을 수 있다(캐시).
  bool glyph(char32_t cp, int sizeIndex, GlyphView* out);
  int pixelSize(int sizeIndex) const { return sizes_[sizeIndex]; }
  int ascent(int sizeIndex) const { return ascents_[sizeIndex]; }
  int bpp() const { return bpp_; }

 private:
  ByteSource* src_ = nullptr;
  int bpp_ = 4;
  int sizes_[2] = {64, 44};
  int ascents_[2] = {56, 38};
  uint32_t count_ = 0;
  static constexpr uint32_t kHeader = 4 + 1 + 1 + 2 + 2 + 4;
  static constexpr uint32_t kEntry = 12;
  static constexpr size_t kCacheMax = 200;

  using Key = uint64_t;
  std::map<Key, std::pair<std::vector<uint8_t>, std::list<Key>::iterator>> cache_;
  std::list<Key> lru_;

  bool findOffset(char32_t cp, int sizeIndex, uint32_t* off);
};

}  // namespace eink::fw
