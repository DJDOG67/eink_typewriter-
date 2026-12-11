#include "wokwi_mock.hpp"

#include <cstring>

namespace wokwi_mock {
World& world() {
  static World w;
  return w;
}
void reset() { world() = World{}; }
int findPin(const std::string& name, int chip) {
  auto& w = world();
  for (size_t i = 0; i < w.pins.size(); ++i)
    if (w.pins[i].name == name && w.pins[i].chip == chip) return static_cast<int>(i);
  return -1;
}
}  // namespace wokwi_mock

using namespace wokwi_mock;

extern "C" {

pin_t pin_init(const char* name, uint32_t mode) {
  Pin p;
  p.name = name;
  p.chip = world().currentChip;
  p.mode = mode;
  p.value = mode == OUTPUT_HIGH ? 1 : 0;
  world().pins.push_back(p);
  return static_cast<pin_t>(world().pins.size() - 1);
}
uint32_t pin_read(pin_t pin) {
  auto& w = world();
  if (w.readHook) return w.readHook(pin);
  const Pin& p = w.pins[static_cast<size_t>(pin)];
  if (p.mode == INPUT_PULLUP && !p.external) return 1;
  return p.value;
}
void pin_write(pin_t pin, uint32_t value) { world().pins[static_cast<size_t>(pin)].value = value; }
bool pin_watch(pin_t pin, const pin_watch_config_t* config) {
  auto& p = world().pins[static_cast<size_t>(pin)];
  p.watch = *config;
  p.watched = true;
  return true;
}
void pin_watch_stop(pin_t pin) { world().pins[static_cast<size_t>(pin)].watched = false; }
void pin_mode(pin_t pin, uint32_t value) {
  auto& p = world().pins[static_cast<size_t>(pin)];
  p.mode = value;
  if (value == OUTPUT_HIGH) p.value = 1;
  if (value == OUTPUT_LOW) p.value = 0;
}
float pin_adc_read(pin_t) { return 0; }
float pin_dac_write(pin_t, float v) { return v; }
uint32_t attr_init(const char* name, uint32_t def) {
  auto& w = world();
  auto it = w.attrValues.find(name);
  w.attrs.push_back({name, it != w.attrValues.end() ? it->second : def});
  return static_cast<uint32_t>(w.attrs.size() - 1);
}
uint32_t attr_read(uint32_t id) {
  auto& w = world();
  auto it = w.attrValues.find(w.attrs[id].first);
  return it != w.attrValues.end() ? it->second : w.attrs[id].second;
}
float attr_read_float(uint32_t id) { return static_cast<float>(attr_read(id)); }
i2c_dev_t i2c_init(const i2c_config_t* c) {
  world().i2cs.push_back(*c);
  return static_cast<i2c_dev_t>(world().i2cs.size() - 1);
}
uart_dev_t uart_init(const uart_config_t*) { return 0; }
bool uart_write(uart_dev_t, uint8_t*, uint32_t) { return true; }
spi_dev_t spi_init(const spi_config_t* c) {
  world().spis.push_back(*c);
  return static_cast<spi_dev_t>(world().spis.size() - 1);
}
void spi_start(const spi_dev_t, uint8_t* buffer, uint32_t count) {
  world().spiBuf = buffer;
  world().spiCount = count;
}
void spi_stop(const spi_dev_t) { world().spiBuf = nullptr; }
wokwi_timer_t timer_init(const timer_config_t* c) {
  world().timers.push_back(*c);
  return static_cast<wokwi_timer_t>(world().timers.size() - 1);
}
void timer_start(const wokwi_timer_t, uint32_t, bool) {}
void timer_start_ns_d(const wokwi_timer_t, double, bool) {}
void timer_stop(const wokwi_timer_t) {}
double get_sim_nanos_d(void) { return 0; }
buffer_t framebuffer_init(uint32_t* w, uint32_t* h) {
  *w = world().fbW;
  *h = world().fbH;
  world().fb.assign(static_cast<size_t>(*w) * *h * 4, 0);
  return 1;
}
void buffer_read(buffer_t, uint32_t offset, uint8_t* data, uint32_t n) {
  std::memcpy(data, world().fb.data() + offset, n);
}
void buffer_write(buffer_t, uint32_t offset, uint8_t* data, uint32_t n) {
  if (offset + n <= world().fb.size()) std::memcpy(world().fb.data() + offset, data, n);
}
}
