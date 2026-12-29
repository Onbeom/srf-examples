#pragma once
// 벨트에 놓을 물건을 고른다: 종류를 뽑고, 그 종류를 만드는 것들 (물건 파일 · 지어낸 모양) 가운데 하나에게 시킨다. 값은 설정의 items
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "items/item_maker.hpp"
#include "prints/print_source.hpp"

namespace openarm_recycling::data_make {

class ItemShop {
 public:
  ItemShop(const srf_engine::Json& items, const std::string& file, const srf_simulator::Paths& paths, const std::filesystem::path& folder);  // file: items 를 적은 설정 파일 (./ 의 기준) · folder: 그린 겉그림을 둘 곳
  [[nodiscard]] Item make(Dice& dice) const;

 private:
  struct Kind {
    double share = 0.0;
    std::vector<std::pair<double, std::unique_ptr<ItemMaker>>> makers;  // 몫과 만드는 것
  };

  std::unique_ptr<PrintSource> prints_;
  std::vector<Kind> kinds_;
};

}  // namespace openarm_recycling::data_make
