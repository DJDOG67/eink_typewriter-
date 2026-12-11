// font.bin 만들기 (PC에서 실행)
//   fontgen <글꼴.otf> <출력.bin> [--bpp 1|4] [--set full|ks2350]
//   full   : 한글 11,172자 + ASCII + 원고지 문장부호 (실물 기기 SD 카드용, 기본)
//   ks2350 : 자주 쓰는 한글 2,350자 + ASCII + 문장부호 (Wokwi 시뮬레이션용)
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "tools/fontgen/font_builder.hpp"

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: fontgen <font.otf> <out.bin> [--bpp 1|4] [--set full|ks2350]\n");
    return 2;
  }
  int bpp = 4;
  std::string set = "full";
  for (int i = 3; i + 1 < argc; i += 2) {
    if (std::strcmp(argv[i], "--bpp") == 0) bpp = std::atoi(argv[i + 1]) == 1 ? 1 : 4;
    else if (std::strcmp(argv[i], "--set") == 0) set = argv[i + 1];
  }
  std::ifstream in(argv[1], std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "cannot open %s\n", argv[1]);
    return 1;
  }
  std::vector<uint8_t> otf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  auto cps = eink::fontgen::basicChars();
  auto hangul = set == "ks2350" ? eink::fontgen::ks2350Hangul() : eink::fontgen::allHangul();
  cps.insert(cps.end(), hangul.begin(), hangul.end());
  const auto bin = eink::fontgen::buildFont(otf, cps, bpp);
  if (bin.empty()) {
    std::fprintf(stderr, "font build failed\n");
    return 1;
  }
  std::ofstream out(argv[2], std::ios::binary);
  out.write(reinterpret_cast<const char*>(bin.data()), static_cast<std::streamsize>(bin.size()));
  if (!out) {
    std::fprintf(stderr, "cannot write %s\n", argv[2]);
    return 1;
  }
  std::printf("wrote %s: %zu bytes, %d bpp, %s\n", argv[2], bin.size(), bpp, set.c_str());
  return 0;
}
