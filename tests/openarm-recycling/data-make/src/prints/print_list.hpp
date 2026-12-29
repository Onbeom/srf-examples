#pragma once
// 정해 둔 그림들 가운데 하나 (test_new)
#include <utility>
#include <vector>

#include "prints/print_source.hpp"

namespace openarm_recycling::data_make {

class PrintList : public PrintSource {
 public:
  explicit PrintList(std::vector<std::string> paths) : paths_(std::move(paths)) {}
  Print next(Dice& dice) override { return {paths_[dice.index(paths_.size())], {0.8, 0.8, 0.8}, {}, {}, {}}; }

 private:
  std::vector<std::string> paths_;
};

}  // namespace openarm_recycling::data_make
