#pragma once
// 그림 (images/000001.png) · 물건의 번호를 화소로 가진 마스크 (masks/000001.png) 와 정답 (labels.jsonl, 한 줄에 한 장) 을 폴더에 쓴다
#include <filesystem>
#include <fstream>
#include <string>

#include "camera/picture.hpp"
#include "camera/shot.hpp"
#include "srf_engine/util/json.hpp"

namespace openarm_recycling::data_make {

class PictureWriter {
 public:
  explicit PictureWriter(const std::string& folder);
  void write(const Shot& shot, const Picture& picture, const srf_engine::Json& scene);  // scene: 장면의 값들 (씨 · 벨트의 빠르기 …), 정답에 그대로 적는다. 못 쓰면 던진다
  [[nodiscard]] int written() const { return written_; }

  // 누운 물건의 긴 축이 화면에서 놓인 각 (도, x 축에서 아래로 +, -90 … 90). 카메라를 향해 있어 짧게 보이면 없다 (null)
  static srf_engine::Json axis_deg(const srf_simulator::render::Camera& lens, const Thing& thing);

 private:
  std::filesystem::path folder_;
  std::ofstream labels_;
  int written_ = 0;
};

}  // namespace openarm_recycling::data_make
