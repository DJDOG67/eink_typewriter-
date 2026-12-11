#include "panel_inputs.hpp"

namespace eink::fw {

bool PanelInputs::Deb::feed(bool v, uint32_t now) {
  if (!init) {
    init = true;
    stable = cand = v;
    since = now;
    return true;
  }
  if (v != cand) {
    cand = v;
    since = now;
  }
  if (cand != stable && now - since >= kDebounceMs) {
    stable = cand;
    return true;
  }
  return false;
}

Mode PanelInputs::mode() const {
  if (selA_.stable) return Mode::Draft;
  if (selB_.stable) return Mode::Archive;
  return Mode::Revise;
}

PanelInputs::Changes PanelInputs::feed(const RawInputs& raw, uint32_t now) {
  Changes c;
  if (lever_.feed(raw.leverLow, now)) c.lever = lever_.stable;
  if (cover_.feed(raw.coverLow, now)) c.cover = cover_.stable;
  const bool a = selA_.feed(raw.selA_low, now);
  const bool b = selB_.feed(raw.selB_low, now);
  if (a || b) c.mode = mode();

  if (first_) {
    first_ = false;
    c.sheet = false;
  }
  if (pendingSheet_) {
    pendingSheet_ = false;
    c.sheet = sheetIn_;
  }
  if (!sheetIn_) {
    lowTiming_ = false;
    if (raw.hrdy && (!probed_ || now - lastProbe_ >= kProbeEveryMs)) {
      probed_ = true;
      lastProbe_ = now;
      c.probeNeeded = true;
    }
  } else if (raw.hrdy) {
    lowTiming_ = false;
  } else {
    if (!lowTiming_) {
      lowTiming_ = true;
      lowSince_ = now;
    } else if (now - lowSince_ >= kRemovedAfterMs) {
      sheetIn_ = false;
      lowTiming_ = false;
      probed_ = false;
      c.sheet = false;
    }
  }
  return c;
}

void PanelInputs::probeResult(bool ok, uint32_t now) {
  lastProbe_ = now;
  if (ok && !sheetIn_) {
    sheetIn_ = true;
    pendingSheet_ = true;
  }
}

}  // namespace eink::fw
