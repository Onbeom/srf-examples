#include "output/picture_writer.hpp"

#include <QImage>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace openarm_recycling::data_make {

using srf_engine::Json;
using srf_simulator::render::Pose;
using srf_simulator::render::Vec3;

namespace {

Json list(const Vec3& v) {
  Json out = Json::array();
  for (const double x : {v.x, v.y, v.z}) out.push(std::round(x * 1e5) / 1e5);
  return out;
}

// 한 장의 정답. objects 의 칸 이름은 rl_recycling 의 labels.jsonl 과 같다: variant 가 검출기의 종류
Json label_of(const std::string& image, const Shot& shot, const Picture& picture, const Json& scene) {
  const auto& lens = shot.lens;
  Json label = Json::object(), camera = Json::object(), pose = Json::object(), turn = Json::array(), objects = Json::array();
  for (const auto& row : lens.world_from_optical.r) for (const double x : row) turn.push(std::round(x * 1e6) / 1e6);
  pose["t"] = list(lens.world_from_optical.t), pose["r"] = turn;
  camera["name"] = shot.camera, camera["fx"] = lens.fx, camera["fy"] = lens.fy, camera["cx"] = lens.cx, camera["cy"] = lens.cy, camera["world_from_optical"] = pose;
  for (const auto& one : picture.seen) {
    const Thing& thing = *one.thing;
    const Vec3 d{thing.center.x - lens.world_from_optical.t.x, thing.center.y - lens.world_from_optical.t.y, thing.center.z - lens.world_from_optical.t.z};
    Json box = Json::array(), object = Json::object();
    for (const int x : {one.x0, one.y0, one.x1, one.y1}) box.push(x);
    object["variant"] = thing.kind, object["item"] = thing.variant, object["crushed"] = thing.crushed, object["visible"] = one.pixels >= 40, object["bbox"] = box;
    object["pixels"] = one.pixels, object["visible_ratio"] = std::round(1000.0 * one.pixels / std::max(one.whole, 1)) / 1000, object["truncated"] = one.cut;
    object["lying"] = thing.lying(), object["axis_deg"] = thing.kind == "other" || !thing.lying() ? Json() : PictureWriter::axis_deg(lens, thing);
    object["center"] = list(thing.center), object["axis"] = list(thing.axis), object["distance"] = std::round(std::hypot(d.x, d.y, d.z) * 1000) / 1000;
    objects.push(object);
  }
  label["image"] = image, label["width"] = picture.width, label["height"] = picture.height, label["camera"] = camera, label["scene"] = scene, label["objects"] = objects, label["markers"] = Json::array();
  return label;
}

}  // namespace

PictureWriter::PictureWriter(const std::string& folder) : folder_(folder) {
  for (const char* kind : {"images", "masks"}) std::filesystem::create_directories(folder_ / kind);
  labels_.open(folder_ / "labels.jsonl");
}

void PictureWriter::write(const Shot& shot, const Picture& picture, const Json& scene) {
  char file[16];
  std::snprintf(file, sizeof(file), "%06d.png", ++written_);
  const std::string name = std::string("images/") + file, mask = std::string("masks/") + file;
  const auto save = [this](const QImage& image, const std::string& to) {
    if (!image.save(QString::fromStdString((folder_ / to).string()))) throw std::runtime_error("cannot write " + to);
  };
  save(QImage(picture.rgb.data(), picture.width, picture.height, picture.width * 3, QImage::Format_RGB888), name);
  save(QImage(picture.mask.data(), picture.width, picture.height, picture.width, QImage::Format_Grayscale8), mask);
  Json label = label_of(name, shot, picture, scene);
  label["mask"] = mask;  // objects 의 i 번째 물건 = 화소의 값 i + 1
  labels_ << label.dump() << "\n";
  if (!labels_.flush()) throw std::runtime_error("cannot write labels.jsonl");
}

Json PictureWriter::axis_deg(const srf_simulator::render::Camera& lens, const Thing& thing) {
  double u[2], v[2];
  for (const int end : {0, 1}) {
    const double k = (end == 0 ? -0.5 : 0.5) * thing.height;
    const Pose& eye = lens.world_from_optical;
    const Vec3 d{thing.center.x + k * thing.axis.x - eye.t.x, thing.center.y + k * thing.axis.y - eye.t.y, thing.center.z + k * thing.axis.z - eye.t.z};
    double p[3];
    for (std::size_t c = 0; c < 3; ++c) p[c] = eye.r[0][c] * d.x + eye.r[1][c] * d.y + eye.r[2][c] * d.z;
    if (p[2] < 0.02) return {};
    u[end] = lens.fx * p[0] / p[2], v[end] = lens.fy * p[1] / p[2];
  }
  const double du = u[1] - u[0], dv = v[1] - v[0];
  if (std::hypot(du, dv) < 6.0) return {};
  double angle = std::atan2(dv, du) * 180.0 / 3.14159265358979;
  if (angle > 90.0) angle -= 180.0;
  if (angle <= -90.0) angle += 180.0;
  return std::round(angle * 100) / 100;
}

}  // namespace openarm_recycling::data_make
