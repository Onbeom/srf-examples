#pragma once
// 벨트 앞 끝에 물건을 하나씩 떨어뜨리고, 끝난 지 오랜 것은 치운다: 무엇을 · 어디에 · 언제가 모두 씨에서 나온다
#include <QTemporaryDir>

#include <cstdint>
#include <string>
#include <vector>

#include "dice.hpp"
#include "items/item_shop.hpp"
#include "items/line_item.hpp"
#include "srf_simulator/world.hpp"

namespace openarm_recycling {

class ItemFeeder {
 public:
  ItemFeeder(const srf_engine::Json& line, const srf_simulator::Paths& paths, std::uint32_t seed);  // line: configs/line.yaml. 겉그림에 글자를 쓰므로 QGuiApplication 이 있어야 한다
  void update(srf_simulator::World& world);  // 시뮬레이션 스레드에서 걸음마다
  [[nodiscard]] std::string report() const;  // 난간 사이보다 넓어 안 내보낸 것들 (영어)
  [[nodiscard]] std::vector<LineItem>& items() { return items_; }  // 나온 차례로

 private:
  void clear(srf_simulator::World& world);

  srf_engine::Json feed_;
  double top_;             // m: 벨트의 윗면
  double half_;            // m: 벨트의 가운데에서 난간까지
  QTemporaryDir prints_;  // 그린 겉그림
  ItemShop shop_;
  std::uint32_t seed_;
  Dice dice_;              // 언제 · 어디에
  std::size_t keep_;
  double next_ = 0.0;  // s
  std::vector<LineItem> items_;
  std::vector<std::string> too_wide_;
};

}  // namespace openarm_recycling
