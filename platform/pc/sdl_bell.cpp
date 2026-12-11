#include "platform/pc/sdl_bell.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace eink::pc {

namespace {

constexpr float kPi = 3.14159265f;

void addTone(std::vector<float>& buf, int rate, int startMs, float hz, int ms, float amp, float decay) {
  const size_t start = static_cast<size_t>(rate) * static_cast<size_t>(startMs) / 1000;
  const size_t n = static_cast<size_t>(rate) * static_cast<size_t>(ms) / 1000;
  if (buf.size() < start + n) buf.resize(start + n, 0.0f);
  for (size_t i = 0; i < n; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(rate);
    const float env = decay > 0 ? std::exp(-t * decay) : 1.0f;
    const float fadeOut = std::min(1.0f, static_cast<float>(n - i) / (rate * 0.003f));
    buf[start + i] += amp * env * fadeOut * std::sin(2 * kPi * hz * t);
  }
}

}  // namespace

SdlBell::SdlBell(DevicePanel& panel) : panel_(panel) {
  SDL_AudioSpec want{}, have{};
  want.freq = 44100;
  want.format = AUDIO_F32SYS;
  want.channels = 1;
  want.samples = 512;
  dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
  if (dev_ != 0) {
    rate_ = have.freq;
    SDL_PauseAudioDevice(dev_, 0);
  }
}

SdlBell::~SdlBell() {
  if (dev_ != 0) SDL_CloseAudioDevice(dev_);
}

void SdlBell::ring(BellTone tone, bool covered) {
  panel_.flash(tone, covered, SDL_GetTicks64());
  if (covered || dev_ == 0) return;
  std::vector<float> buf;
  switch (tone) {
    case BellTone::Tick:
      addTone(buf, rate_, 0, 2000.0f, 15, 0.08f, 0.0f);
      break;
    case BellTone::Ding:
      addTone(buf, rate_, 0, 1800.0f, 300, 0.35f, 9.0f);
      break;
    case BellTone::DingDing:
      addTone(buf, rate_, 0, 1800.0f, 300, 0.35f, 9.0f);
      addTone(buf, rate_, 180, 1800.0f, 300, 0.35f, 9.0f);
      break;
  }
  for (float& s : buf) s = std::max(-1.0f, std::min(1.0f, s));
  SDL_QueueAudio(dev_, buf.data(), static_cast<Uint32>(buf.size() * sizeof(float)));
}

}  // namespace eink::pc
