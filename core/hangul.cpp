#include "core/hangul.hpp"

namespace eink {

namespace {

constexpr char32_t kSyllableBase = 0xAC00;
constexpr char32_t kCompatVowelBase = 0x314F;  // ㅏ

// 초성 순서의 호환 자모
constexpr char32_t kChoCompat[19] = {
    0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143, 0x3145,
    0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E};

// 종성 순서의 호환 자모 (0은 없음)
constexpr char32_t kJongCompat[28] = {
    0,      0x3131, 0x3132, 0x3133, 0x3134, 0x3135, 0x3136, 0x3137, 0x3139, 0x313A,
    0x313B, 0x313C, 0x313D, 0x313E, 0x313F, 0x3140, 0x3141, 0x3142, 0x3144, 0x3145,
    0x3146, 0x3147, 0x3148, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E};

int choIndex(char32_t compat) {
  for (int i = 0; i < 19; ++i)
    if (kChoCompat[i] == compat) return i;
  return -1;
}

int jongIndex(char32_t compat) {
  for (int i = 1; i < 28; ++i)
    if (kJongCompat[i] == compat) return i;
  return 0;
}

// 겹받침: (앞 종성, 뒤 자음) → 겹받침 종성
struct JongPair { int first; char32_t second; int combined; };
constexpr JongPair kJongPairs[] = {
    {1, 0x3145, 3},    // ㄱ+ㅅ=ㄳ
    {4, 0x3148, 5},    // ㄴ+ㅈ=ㄵ
    {4, 0x314E, 6},    // ㄴ+ㅎ=ㄶ
    {8, 0x3131, 9},    // ㄹ+ㄱ=ㄺ
    {8, 0x3141, 10},   // ㄹ+ㅁ=ㄻ
    {8, 0x3142, 11},   // ㄹ+ㅂ=ㄼ
    {8, 0x3145, 12},   // ㄹ+ㅅ=ㄽ
    {8, 0x314C, 13},   // ㄹ+ㅌ=ㄾ
    {8, 0x314D, 14},   // ㄹ+ㅍ=ㄿ
    {8, 0x314E, 15},   // ㄹ+ㅎ=ㅀ
    {17, 0x3145, 18},  // ㅂ+ㅅ=ㅄ
};

// 겹모음: (앞 중성, 뒤 중성) → 겹모음 중성
struct JungPair { int first; int second; int combined; };
constexpr JungPair kJungPairs[] = {
    {8, 0, 9},     // ㅗ+ㅏ=ㅘ
    {8, 1, 10},    // ㅗ+ㅐ=ㅙ
    {8, 20, 11},   // ㅗ+ㅣ=ㅚ
    {13, 4, 14},   // ㅜ+ㅓ=ㅝ
    {13, 5, 15},   // ㅜ+ㅔ=ㅞ
    {13, 20, 16},  // ㅜ+ㅣ=ㅟ
    {18, 20, 19},  // ㅡ+ㅣ=ㅢ
};

int combineJong(int jong, char32_t consonant) {
  for (const auto& p : kJongPairs)
    if (p.first == jong && p.second == consonant) return p.combined;
  return 0;
}

int combineJung(int jung, int vowel) {
  for (const auto& p : kJungPairs)
    if (p.first == jung && p.second == vowel) return p.combined;
  return -1;
}

// 2벌식 자판: ASCII → 호환 자모
char32_t jamoForKey(char ascii) {
  switch (ascii) {
    case 'R': return 0x3132;  // ㄲ
    case 'E': return 0x3138;  // ㄸ
    case 'Q': return 0x3143;  // ㅃ
    case 'T': return 0x3146;  // ㅆ
    case 'W': return 0x3149;  // ㅉ
    case 'O': return 0x3152;  // ㅒ
    case 'P': return 0x3156;  // ㅖ
    default: break;
  }
  char c = ascii;
  if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  switch (c) {
    case 'r': return 0x3131;  // ㄱ
    case 's': return 0x3134;  // ㄴ
    case 'e': return 0x3137;  // ㄷ
    case 'f': return 0x3139;  // ㄹ
    case 'a': return 0x3141;  // ㅁ
    case 'q': return 0x3142;  // ㅂ
    case 't': return 0x3145;  // ㅅ
    case 'd': return 0x3147;  // ㅇ
    case 'w': return 0x3148;  // ㅈ
    case 'c': return 0x314A;  // ㅊ
    case 'z': return 0x314B;  // ㅋ
    case 'x': return 0x314C;  // ㅌ
    case 'v': return 0x314D;  // ㅍ
    case 'g': return 0x314E;  // ㅎ
    case 'k': return 0x314F;  // ㅏ
    case 'o': return 0x3150;  // ㅐ
    case 'i': return 0x3151;  // ㅑ
    case 'j': return 0x3153;  // ㅓ
    case 'p': return 0x3154;  // ㅔ
    case 'u': return 0x3155;  // ㅕ
    case 'h': return 0x3157;  // ㅗ
    case 'y': return 0x315B;  // ㅛ
    case 'n': return 0x315C;  // ㅜ
    case 'b': return 0x3160;  // ㅠ
    case 'm': return 0x3161;  // ㅡ
    case 'l': return 0x3163;  // ㅣ
    default: return 0;
  }
}

bool isVowel(char32_t compat) { return compat >= 0x314F && compat <= 0x3163; }

}  // namespace

char32_t Dubeolsik::current() const {
  if (cho_ >= 0 && jung_ >= 0)
    return kSyllableBase + static_cast<char32_t>((cho_ * 21 + jung_) * 28 + jong_);
  if (cho_ >= 0) return kChoCompat[cho_];
  if (jung_ >= 0) return kCompatVowelBase + static_cast<char32_t>(jung_);
  return 0;
}

bool Dubeolsik::composing() const { return cho_ >= 0 || jung_ >= 0; }

void Dubeolsik::reset() {
  cho_ = -1;
  jung_ = -1;
  jong_ = 0;
  history_.clear();
}

void Dubeolsik::pushHistory() { history_.push_back({cho_, jung_, jong_}); }

Dubeolsik::Output Dubeolsik::flush() {
  Output out;
  if (char32_t c = current()) out.committed += c;
  reset();
  return out;
}

Dubeolsik::Output Dubeolsik::key(char ascii) {
  Output out;
  const char32_t jamo = jamoForKey(ascii);

  if (jamo == 0) {  // 자모가 아닌 문자: 조합 확정 후 그대로 붙인다
    out = flush();
    out.committed += static_cast<char32_t>(static_cast<unsigned char>(ascii));
    return out;
  }

  if (!isVowel(jamo)) {
    const int asCho = choIndex(jamo);
    if (cho_ >= 0 && jung_ >= 0) {
      if (jong_ == 0) {
        const int j = jongIndex(jamo);
        if (j > 0) { pushHistory(); jong_ = j; out.composing = current(); return out; }
      } else {
        const int c = combineJong(jong_, jamo);
        if (c > 0) { pushHistory(); jong_ = c; out.composing = current(); return out; }
      }
    }
    // 새 음절의 초성으로 시작
    out = flush();
    pushHistory();
    cho_ = asCho;
    out.composing = current();
    return out;
  }

  const int vowel = static_cast<int>(jamo - kCompatVowelBase);

  if (jong_ > 0) {
    // 받침을 다음 음절의 초성으로 넘긴다
    int keepJong = 0;
    char32_t moved = kJongCompat[jong_];
    for (const auto& p : kJongPairs) {
      if (p.combined == jong_) { keepJong = p.first; moved = p.second; break; }
    }
    jong_ = keepJong;
    out.committed += current();
    reset();
    pushHistory();
    cho_ = choIndex(moved);
    pushHistory();
    jung_ = vowel;
    out.composing = current();
    return out;
  }

  if (jung_ >= 0) {
    const int c = combineJung(jung_, vowel);
    if (c >= 0) { pushHistory(); jung_ = c; out.composing = current(); return out; }
    out = flush();
    pushHistory();
    jung_ = vowel;
    out.composing = current();
    return out;
  }

  // 초성만 있거나 비어 있음
  pushHistory();
  jung_ = vowel;
  out.composing = current();
  return out;
}

Dubeolsik::Output Dubeolsik::backspace() {
  Output out;
  if (history_.empty()) {
    lastBackspaceConsumed_ = false;
    return out;
  }
  const State s = history_.back();
  history_.pop_back();
  cho_ = s.cho;
  jung_ = s.jung;
  jong_ = s.jong;
  lastBackspaceConsumed_ = true;
  out.composing = current();
  return out;
}

}  // namespace eink
