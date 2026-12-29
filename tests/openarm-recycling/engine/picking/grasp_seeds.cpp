#include "engine/picking/grasp_seeds.hpp"

#include <cmath>
#include <cstdlib>
#include <thread>

#include "srf_engine/math.hpp"

namespace openarm_recycling {

using srf_manipulation::Joints;

GraspSeeds::GraspSeeds(const ArmModel& arm, const srf_manipulation::PlanningScene& scene, std::array<double, 2> x, double top, const Joints& wait)
    : from_(x[0]), top_(top), across_(2 * static_cast<int>(std::lround(kReach / kStep)) + 1), along_(static_cast<int>(std::lround((x[1] - x[0]) / kStep)) + 1) {
  cells_.resize(static_cast<std::size_t>(along_ * across_ * kClosings) * kHeights.size() * kLeans.size());
  std::vector<std::jthread> workers;  // 방향마다 하나: 옆자리의 해에서 이어 간다
  for (int part = 0; part < 4; ++part) {
    workers.emplace_back([&, part] {
      for (int c = part; c < kClosings; c += 4) for (std::size_t t = 0; t < kLeans.size(); ++t) for (std::size_t z = 0; z < kHeights.size(); ++z) for (int i = 0; i < along_; ++i) for (int j = 0; j < across_; ++j) {
        const srf_engine::msgs::Transform tip{{from_ + i * kStep, j * kStep - kReach, top_ + kHeights[z]}, arm.downward(c * 2 * srf_engine::math::kPi / kClosings, kLeans[t].tilt, kLeans[t].outward)};
        const auto good = [&](const Joints& q) { return scene.why_invalid(q).empty(); };
        const Joints* beside = j > 0 && cells_[index(i, j - 1, z, c, t)] ? &*cells_[index(i, j - 1, z, c, t)] : i > 0 && cells_[index(i - 1, j, z, c, t)] ? &*cells_[index(i - 1, j, z, c, t)] : nullptr;
        Joints q;
        if ((beside != nullptr && arm.follow(tip, *beside, q) && good(q)) || (arm.solve(tip, wait, q) && good(q))) cells_[index(i, j, z, c, t)] = q;
      }
    });
  }
}

std::size_t GraspSeeds::index(int x, int y, std::size_t z, int closing, std::size_t lean) const {
  return (((static_cast<std::size_t>(closing) * kLeans.size() + lean) * kHeights.size() + z) * static_cast<std::size_t>(along_) + static_cast<std::size_t>(x)) * static_cast<std::size_t>(across_) + static_cast<std::size_t>(y);
}

const Joints* GraspSeeds::near(double x, double y, double z, double closing, std::size_t lean) const {
  const int i = static_cast<int>(std::lround((x - from_) / kStep)), j = static_cast<int>(std::lround((y + kReach) / kStep));
  if (i < 0 || i >= along_ || j < 0 || j >= across_) return nullptr;
  std::size_t height = 0;
  for (std::size_t k = 1; k < kHeights.size(); ++k) if (std::abs(z - top_ - kHeights[k]) < std::abs(z - top_ - kHeights[height])) height = k;
  const int turn = static_cast<int>(std::lround(closing * kClosings / (2 * srf_engine::math::kPi)));
  const auto& cell = cells_[index(i, j, height, ((turn % kClosings) + kClosings) % kClosings, lean)];
  return cell ? &*cell : nullptr;
}

}  // namespace openarm_recycling
