// 늘인 물건의 크기, 화면에서의 긴 축, 지어낸 모양 · 겉그림
#include <QGuiApplication>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "items/item_shop.hpp"
#include "output/picture_writer.hpp"

using namespace openarm_recycling::data_make;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

void stretched_item() {
  const auto shop = [](double along) {
    const auto text = R"({prints: [package://srf_simulator/textures/paper.jpg], kinds: {can: {share: 1, crushed: 0, files: [package://srf_simulator/objects/plain_can.yaml, package://srf_simulator/objects/plain_can_crushed.yaml], across: [1, 1], flat: [1, 1], look: {}, along: [)" + std::to_string(along) + ", " + std::to_string(along) + "]}}}";
    Dice dice(1);
    return ItemShop(srf_engine::yaml::parse(text), "", srf_simulator::with_simulator_package({}), {}).make(dice);
  };
  const Item one = shop(1.0), two = shop(2.0);
  check(!one.crushed && one.kind == "can", "a share of 0 crushed gives no crushed can");
  check(one.height > 0.08 && std::abs(two.height - 2.0 * one.height) < 1e-6 && std::abs(two.radius - one.radius) < 1e-6, "only the length is doubled");
}

void axis_on_the_picture() {
  srf_simulator::render::Camera lens;
  lens.fx = lens.fy = 300.0;
  Thing thing;
  thing.center = {0.0, 0.0, 1.0}, thing.axis = {std::cos(0.5), std::sin(0.5), 0.0}, thing.height = 0.1;  // 카메라 앞 1 m
  check(std::abs(PictureWriter::axis_deg(lens, thing).as_double() - 0.5 * 180.0 / 3.14159265358979) < 0.01, "the angle is measured from x towards y (down)");
  thing.axis = {0.0, 0.0, 1.0};
  check(PictureWriter::axis_deg(lens, thing).is_null(), "an axis that points at the camera has no angle");
}

void made_items() {
  const std::string shapes = "shapes: {can: {diameter: [0.05, 0.067], height: [0.12, 0.13], neck: [[0.8, 0.9]], neck_height: [0.01, 0.02], foot_height: [0.004, 0.01], ribs: 0.5, bare: 0, dented: 0.5, colored_lid: 0.5, painted_neck: 0.5, painted_foot: 0.5, tab: 1, open: 1, avoid: [[0.06, 0.125]], apart: 0.004}, crush: {dents: [1, 4], dent_depth: [0.05, 0.3], flat: [0.3, 0.75], shorten: [0.1, 0.6], fold: [0.3, 1.2]}}";
  const std::string prints = "prints: {plain: 0, blobs: 1, logo: 1, words: 1, korean: 0.5, small_print: 1, metallic: 0.5, gloss: [0.3, 1], roughness: [0.2, 0.7], fonts: [DejaVu Sans]}";
  const auto folder = std::filesystem::temp_directory_path() / "openarm_recycling_prints";
  for (const bool crushed : {false, true}) {
    const auto items = srf_engine::yaml::parse("{" + prints + ", " + shapes + ", kinds: {can: {share: 1, crushed: " + (crushed ? "1" : "0") + ", made: {can: 1}}}}");
    const ItemShop shop(items, "", srf_simulator::with_simulator_package({}), folder);
    Dice dice(3);
    for (int i = 0; i < 40; ++i) {
      const Item item = shop.make(dice);
      check(item.kind == "can" && item.crushed == crushed && item.config.physics.mass.has_value(), "a made can says what it is");
      float low = 1.0F, high = -1.0F;
      for (const auto& [name, part] : item.config.parts) if (part.mesh) for (const auto& p : part.mesh->positions) low = std::min(low, p[2]), high = std::max(high, p[2]), check(std::isfinite(p[0] + p[1] + p[2]) && std::hypot(p[0], p[1]) < 0.2, "no point flies away");
      check(std::abs(low) < 1e-5 && std::abs(high - item.height) < 1e-5, "it stands on 0 and the solid shape has its height");
      check(std::filesystem::exists(item.config.parts.front().second.surface.texture), "its print is on the disk");
      if (!crushed) check(item.height > 0.119 && item.height < 0.131 && item.radius < 0.036, "a size of the range");
      if (!crushed) check(std::abs(2.0 * item.radius - 0.06) > 0.0035 || std::abs(item.height - 0.125) > 0.0035, "not a size of test_new");
    }
  }
  std::filesystem::remove_all(folder);
}
}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QGuiApplication application(argc, argv);
  made_items();
  stretched_item();
  axis_on_the_picture();
  std::puts("ok");
}
