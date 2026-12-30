#pragma once
// 깊이 그림에서 벨트 위로 솟은 덩어리 하나: 손이 집으려는 물건의 가운데 · 폭 · 높이. 무엇인지는 모른다
#include <optional>

#include "engine/seeing/depth_picture.hpp"
#include "srf_engine/msgs.hpp"

namespace openarm_recycling {

struct BeltLump {
  srf_engine::msgs::Vector3 center;  // m: 폭과 길이의 한가운데, z 는 꼭대기
  double wide = 0.0, along = 0.0;    // m: closing 쪽의 폭, 그 옆쪽의 길이
  bool wide_seen = true, along_seen = true;  // 그쪽의 양 끝이 그림의 가장자리나 손가락에 잘리지 않았다

  // near: 물건이 있다고 아는 자리 (월드), closing: 손가락이 닫히는 쪽 (월드의 각), top: 벨트의 윗면, hand: 찍힌 때의 손끝 (월드), finger: 손가락 하나가 벌린 만큼 (m)
  [[nodiscard]] static std::optional<BeltLump> find(const DepthPicture& picture, const srf_engine::msgs::Vector3& near, double closing, double top, const srf_engine::msgs::Transform& hand, double finger);
};

// 벌린 두 손가락 사이에 무엇이 남아 있나
[[nodiscard]] bool holds(const DepthPicture& picture, const srf_engine::msgs::Transform& hand);

}  // namespace openarm_recycling
