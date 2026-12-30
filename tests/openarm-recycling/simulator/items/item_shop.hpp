#pragma once
// 벨트에 놓을 물건을 고른다: 종류를 뽑고, 그 종류를 만드는 것들 (물건 파일 · 지어낸 모양) 가운데 하나에게 시킨다. 값은 설정의 items
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "items/item_maker.hpp"
#include "prints/print_source.hpp"

namespace openarm_recycling {

class ItemShop {
 public:
  ItemShop(const srf_engine::Json& items, const std::string& file, const srf_simulator::Paths& paths, const std::filesystem::path& folder);  // file: items 를 적은 설정 파일 (./ 의 기준) · folder: 그린 겉그림을 둘 곳
  [[nodiscard]] Item make(Dice& dice) const;                           // 종류의 몫대로
  [[nodiscard]] Item make(const std::string& shape, Dice& dice) const;  // 지어낸 모양 하나를 이름으로
  [[nodiscard]] static srf_engine::Json only(srf_engine::Json items, const std::string& set);  // 배우지 않는 묶음 (test_new · val): 물건 파일 · 겉그림을 그 이름의 것으로 바꾸고, 지어낸 모양은 뺀다

 private:
  struct Kind {
    double share = 0.0;
    std::vector<std::pair<double, std::unique_ptr<ItemMaker>>> makers;  // 몫과 만드는 것
  };

  std::unique_ptr<PrintSource> prints_;
  std::vector<Kind> kinds_;
  std::map<std::string, const ItemMaker*> shapes_;  // 이름 → kinds_ 의 것
};

}  // namespace openarm_recycling
