#pragma once
#include <string>

#include "hal/hal.hpp"

namespace eink::pc {

// root/manuscripts/YYYY-MM-DD/초고-NN.txt 와 root/state.json
class FileStorage : public hal::Storage {
 public:
  explicit FileStorage(std::string rootUtf8) : root_(std::move(rootUtf8)) {}
  int saveVersion(const std::string& date, const std::string& text) override;
  std::optional<std::string> loadLatest() override;
  std::optional<std::string> loadState() override;
  void saveState(const std::string& json) override;

 private:
  std::string root_;
};

}  // namespace eink::pc
