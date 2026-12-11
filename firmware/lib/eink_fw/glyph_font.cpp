#include "glyph_font.hpp"

#include <cstring>

namespace eink::fw {

namespace {
uint32_t u32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}
size_t rowBytes(int w, int bpp) { return bpp == 1 ? static_cast<size_t>((w + 7) / 8) : static_cast<size_t>((w + 1) / 2); }
}  // namespace

int GlyphView::ink(int x, int y) const {
  if (!px || x < 0 || y < 0 || x >= w || y >= h) return 0;
  const uint8_t* row = px + rowBytes(w, bpp) * static_cast<size_t>(y);
  if (bpp == 1) return (row[x / 8] >> (7 - (x % 8))) & 1 ? 15 : 0;
  const uint8_t b = row[x / 2];
  return (x % 2 == 0) ? (b >> 4) : (b & 0x0F);
}

bool MemorySource::readAt(uint32_t off, uint8_t* dst, size_t n) {
  if (static_cast<size_t>(off) + n > n_) return false;
  std::memcpy(dst, data_ + off, n);
  return true;
}

bool GlyphFont::open(ByteSource& src) {
  src_ = nullptr;
  cache_.clear();
  lru_.clear();
  uint8_t h[kHeader];
  if (src.size() < kHeader || !src.readAt(0, h, kHeader)) return false;
  if (std::memcmp(h, "EKF1", 4) != 0) return false;
  if ((h[4] != 1 && h[4] != 4) || h[5] != 2) return false;
  const uint32_t count = u32(h + 10);
  if (static_cast<uint64_t>(kHeader) + static_cast<uint64_t>(count) * kEntry > src.size()) return false;
  bpp_ = h[4];
  sizes_[0] = h[6];
  sizes_[1] = h[7];
  ascents_[0] = h[8];
  ascents_[1] = h[9];
  count_ = count;
  src_ = &src;
  return true;
}

bool GlyphFont::findOffset(char32_t cp, int sizeIndex, uint32_t* off) {
  uint32_t lo = 0, hi = count_;
  uint8_t e[kEntry];
  while (lo < hi) {
    const uint32_t mid = lo + (hi - lo) / 2;
    if (!src_->readAt(kHeader + mid * kEntry, e, kEntry)) return false;
    const uint32_t c = u32(e);
    if (c == static_cast<uint32_t>(cp)) {
      *off = u32(e + 4 + 4 * sizeIndex);
      return true;
    }
    if (c < static_cast<uint32_t>(cp)) lo = mid + 1;
    else hi = mid;
  }
  return false;
}

bool GlyphFont::glyph(char32_t cp, int sizeIndex, GlyphView* out) {
  if (!src_ || sizeIndex < 0 || sizeIndex > 1) return false;
  const Key key = (static_cast<uint64_t>(cp) << 1) | static_cast<uint64_t>(sizeIndex);
  auto it = cache_.find(key);
  if (it == cache_.end()) {
    uint32_t off = 0;
    if (!findOffset(cp, sizeIndex, &off)) return false;
    uint8_t g[5];
    if (!src_->readAt(off, g, 5)) return false;
    const size_t n = rowBytes(g[2], bpp_) * g[3];
    std::vector<uint8_t> rec(5 + n);
    std::memcpy(rec.data(), g, 5);
    if (n && !src_->readAt(off + 5, rec.data() + 5, n)) return false;
    if (cache_.size() >= kCacheMax) {
      cache_.erase(lru_.back());
      lru_.pop_back();
    }
    lru_.push_front(key);
    it = cache_.emplace(key, std::make_pair(std::move(rec), lru_.begin())).first;
  } else {
    lru_.splice(lru_.begin(), lru_, it->second.second);
  }
  const std::vector<uint8_t>& r = it->second.first;
  out->xoff = static_cast<int8_t>(r[0]);
  out->yoff = static_cast<int8_t>(r[1]);
  out->w = r[2];
  out->h = r[3];
  out->advance = r[4];
  out->bpp = bpp_;
  out->px = r.data() + 5;
  return true;
}

}  // namespace eink::fw
