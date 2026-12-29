// 물건의 견본: 종류마다 한 줄로 세워 찍는다. 배우기 전에 눈으로 본다
//   item_lineup <items.yaml> --config ../artifacts/app.yaml --out lineup.png [--items test_new] [--seed 1] [--count 12]
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "items/item_placement.hpp"
#include "items/item_shop.hpp"
#include "srf_engine/app_config.hpp"
#include "srf_engine/util/args.hpp"
#include "srf_engine/util/yaml.hpp"
#include "srf_simulator/render/gpu_renderer.hpp"
#include "srf_simulator/render/scene_source.hpp"
#include "srf_simulator/world.hpp"

using namespace openarm_recycling;
using srf_engine::Json;

namespace {

constexpr int kCell = 260;     // px
constexpr double kFocal = 700.0, kAway = 0.95;

// 물건 하나를 회색 바닥에 놓고 비스듬히 위에서
QImage portrait(Item item, bool lying, double turn, const srf_simulator::Paths& paths) {
  srf_simulator::WorldConfig config;
  srf_simulator::ObjectConfig floor = srf_simulator::ObjectConfig::load(srf_engine::yaml::resolve_path("package://srf_simulator/objects/box.yaml", "", paths), paths);
  floor.name = "floor", floor.body_type = srf_simulator::BodyType::Static;
  for (auto& [name, part] : floor.parts) part.a = part.b = 2.0, part.z0 = -0.02, part.height = 0.02, part.color = {0.3, 0.31, 0.33}, part.surface = {};
  config.objects.push_back(floor);
  ItemPlacement placement;
  placement.yaw = turn, placement.tip = lying ? ItemPlacement::kLying : ItemPlacement::kStanding;
  item.config.name = "item", item.config.pose = placement.pose(item, {0.0, 0.0, placement.middle_height(item)});
  config.objects.push_back(item.config);
  const srf_simulator::World world(config);
  std::vector<srf_simulator::render::Instance> instances;
  srf_simulator::render::add_basic_world_instances(world, instances);
  srf_simulator::render::Camera camera;
  camera.width = camera.height = kCell, camera.fx = camera.fy = kFocal, camera.cx = camera.cy = kCell / 2.0;
  camera.world_from_optical = srf_simulator::render::Pose::rpy({0.0, -0.7071 * kAway, 0.02 + 0.7071 * kAway}, {-2.35619, 0.0, 0.0});
  srf_simulator::render::Frame frame;
  srf_simulator::render::RenderOptions options;
  options.vignette = 0.0F, options.supersample = 2;
  srf_simulator::render::Lighting light;
  light.key *= 0.7F;
  for (auto* side : {&light.sky, &light.ground}) for (float& channel : *side) channel *= 0.8F;  // 학습 그림의 가운데 밝기
  srf_simulator::render::render_camera(camera, instances, light, frame, options);
  return QImage(frame.rgb.data(), frame.width, frame.height, frame.width * 3, QImage::Format_RGB888).copy();
}

int run(const srf_engine::Args& args) {
  const auto files = args.positional();
  const std::string out = args.get("--out"), app = args.get("--config"), set = args.get("--items");
  const int count = args.get("--count", 12);
  Dice dice(args.get("--seed", 1U));
  if (files.size() != 1 || out.empty() || app.empty() || !args.unknown().empty()) {
    std::fprintf(stderr, "usage: %s <items.yaml> --config artifacts/app.yaml --out lineup.png [--items test_new] [--seed N] [--count N]\n", args.program().c_str());
    return 2;
  }
  const std::string file = std::filesystem::absolute(files[0]).string();
  const auto paths = srf_simulator::with_simulator_package(srf_engine::AppConfig::load(std::filesystem::absolute(app).string()).paths());
  Json items = srf_engine::yaml::load(file);
  if (!set.empty()) items = ItemShop::only(items, set);
  const QTemporaryDir prints;
  std::vector<std::string> kinds;
  for (const auto& [name, values] : items["kinds"].as_object()) if (set.empty() || items[set]["files"].contains(name)) kinds.push_back(name);
  QImage sheet(count * kCell, static_cast<int>(kinds.size()) * (kCell + 34), QImage::Format_RGB888);
  sheet.fill(QColor(18, 18, 20));
  QPainter paint(&sheet);
  QFont font("Noto Sans");
  for (std::size_t row = 0; row < kinds.size(); ++row) {
    const ItemShop shop(items, file, paths, prints.path().toStdString() + "/" + kinds[row]);
    std::vector<std::string> shapes;  // 모양마다 하나씩, 남는 칸은 다시 처음부터
    for (const auto& [name, share] : items["kinds"][kinds[row]]["made"].as_object()) shapes.push_back(name);
    const int top = static_cast<int>(row) * (kCell + 34);
    font.setPixelSize(22), font.setBold(true), paint.setFont(font), paint.setPen(Qt::white);
    paint.drawText(8, top + 25, QString::fromStdString(kinds[row]));
    for (int i = 0; i < count; ++i) {
      Item item = shapes.empty() ? shop.make(dice) : shop.make(shapes[static_cast<std::size_t>(i) % shapes.size()], dice);
      while (shapes.empty() && item.kind != kinds[row]) item = shop.make(dice);
      const std::string name = item.variant;
      const bool lying = item.height > 1.6 * item.radius && dice.chance(0.6);
      paint.drawImage(i * kCell, top + 34, portrait(std::move(item), lying, dice.angle(), paths));
      font.setPixelSize(17), font.setBold(false), paint.setFont(font), paint.setPen(QColor(230, 230, 120));
      paint.drawText(i * kCell + 6, top + 34 + kCell - 8, QString::fromStdString(name));
    }
  }
  paint.end();
  if (!sheet.save(QString::fromStdString(out))) throw std::runtime_error("cannot write " + out);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  const QGuiApplication application(argc, argv);
  try {
    return run(srf_engine::Args(argc, argv));
  } catch (const std::exception& error) {
    std::fprintf(stderr, "item_lineup: %s\n", error.what());
    return 1;
  }
}
