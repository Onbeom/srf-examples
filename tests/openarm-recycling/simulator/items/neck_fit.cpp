#include "items/neck_fit.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace openarm_recycling {

using srf_simulator::SolidPart;
using srf_simulator::SolidShape;

namespace {

constexpr double kStep = 0.002;  // m: 나눌 높이를 이만큼씩 옮겨 본다

// 어느 높이부터 위로 메시가 차지하는 자리
struct Outline {
  double low[2]{1.0, 1.0}, high[2]{-1.0, -1.0}, radius = 0.0;  // radius: 몸통의 축에서
  void add(double x, double y, const SolidPart& body) {
    low[0] = std::min(low[0], x), low[1] = std::min(low[1], y), high[0] = std::max(high[0], x), high[1] = std::max(high[1], y);
    radius = std::max(radius, std::hypot(x - body.x, y - body.y));
  }
  void add(const Outline& other) {
    for (int k = 0; k < 2; ++k) low[k] = std::min(low[k], other.low[k]), high[k] = std::max(high[k], other.high[k]);
    radius = std::max(radius, other.radius);
  }
};

double area(const SolidPart& part) { return part.shape == SolidShape::Cylinder ? 3.14159265358979 * part.a * part.a : 4.0 * part.a * part.b; }

}  // namespace

bool NeckFit::add(Item& item) {
  auto& parts = item.config.parts;
  const auto collides = [](const auto& one) { return one.second.collides; };
  if (std::count_if(parts.begin(), parts.end(), collides) != 1) return false;
  auto& body = std::find_if(parts.begin(), parts.end(), collides)->second;
  if (body.shape != SolidShape::Cylinder && body.shape != SolidShape::Box) return false;

  std::vector<Outline> above(static_cast<std::size_t>(std::ceil(body.height / kStep)) + 1);  // 층마다 꼭대기가 거기 있는 세모들, 다음에 위의 층을 모두 더한다
  for (const auto& [name, part] : parts) {
    if (!part.visible || part.mesh == nullptr) continue;
    const auto& mesh = *part.mesh;
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
      const auto z = [&](std::size_t k) { return mesh.positions[mesh.indices[i + k]][2] + part.z0 - body.z0; };
      const double top = std::max({z(0), z(1), z(2)});
      auto& layer = above[static_cast<std::size_t>(std::clamp(top / kStep, 0.0, static_cast<double>(above.size() - 1)))];
      for (std::size_t k = 0; k < 3; ++k) layer.add(mesh.positions[mesh.indices[i + k]][0] + part.x, mesh.positions[mesh.indices[i + k]][1] + part.y, body);
    }
  }
  for (std::size_t k = above.size() - 1; k > 0; --k) above[k - 1].add(above[k]);

  SolidPart neck;
  double least = 0.99 * area(body) * body.height;
  for (std::size_t k = 1; k < above.size(); ++k) {
    const auto& outline = above[k];
    if (outline.high[0] < outline.low[0]) break;
    SolidPart part = body;
    part.z0 = body.z0 + static_cast<double>(k) * kStep, part.height = body.z0 + body.height - part.z0;
    if (part.height <= 0.0) break;
    if (body.shape == SolidShape::Cylinder) part.a = part.b = std::min(body.a, outline.radius);
    else part.x = (outline.low[0] + outline.high[0]) / 2.0, part.y = (outline.low[1] + outline.high[1]) / 2.0, part.a = (outline.high[0] - outline.low[0]) / 2.0, part.b = (outline.high[1] - outline.low[1]) / 2.0;
    if (const double volume = area(body) * (part.z0 - body.z0) + area(part) * part.height; volume < least) least = volume, neck = part;
  }
  if (neck.z0 <= body.z0) return false;
  body.height = neck.z0 - body.z0;
  parts.emplace_back(kPart, neck);
  return true;
}

}  // namespace openarm_recycling
