#include "world/scene_world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>

#include "srf_simulator/objects/solid/texture_path.hpp"
#include "srf_simulator/render/textures.hpp"
#include "world/scene.hpp"

namespace multi_control::sim {

namespace {
using render::F3;
using render::UV;
constexpr double kPi = 3.14159265358979323846;

F3 f3(double x, double y, double z) { return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)}; }
UV uv(double u, double v) { return {static_cast<float>(u), static_cast<float>(v)}; }

// 화소 (i, j) 의 색을 주는 식으로 텍스처를 굽는다 (j = 0 이 위)
template <typename ColorAt>
std::shared_ptr<const render::Texture> bake(int width, int height, ColorAt color_at) {
  auto texture = std::make_shared<render::Texture>();
  texture->width = width, texture->height = height;
  texture->rgba.resize(static_cast<std::size_t>(width) * height * 4);
  for (int j = 0; j < height; ++j) {
    for (int i = 0; i < width; ++i) {
      const scene::Color c = color_at(i, j);
      std::uint8_t* pixel = &texture->rgba[(static_cast<std::size_t>(j) * width + i) * 4];
      for (int k = 0; k < 3; ++k) pixel[k] = static_cast<std::uint8_t>(std::clamp(c[k], 0.0, 255.0));
      pixel[3] = 255;
    }
  }
  return texture;
}

render::Material textured(std::shared_ptr<const render::Texture> texture) {
  render::Material material;
  material.texture = std::move(texture);
  material.specular = 0.03F;
  return material;
}

// 네 꼭짓점 (바깥에서 볼 때 반시계) → 삼각형 둘
void quad(render::Mesh& mesh, const std::array<F3, 4>& p, const std::array<F3, 4>& n, const std::array<UV, 4>& t) {
  mesh.add({p[0], p[1], p[2]}, {n[0], n[1], n[2]}, {t[0], t[1], t[2]});
  mesh.add({p[0], p[2], p[3]}, {n[0], n[2], n[3]}, {t[0], t[2], t[3]});
}

// 바닥: 월드가 정한 범위 · 격자 (굴곡 · 언덕 · 경사로가 메시에 들어 있다) · 무늬 화소
render::Instance terrain() {
  const scene::World& w = scene::world();
  const double x0 = w.x0, x1 = w.x1, y0 = w.y0, y1 = w.y1, pixel = w.ground_pixel;
  const auto texture = w.arena ? nullptr
                               : bake(static_cast<int>((x1 - x0) / pixel), static_cast<int>((y1 - y0) / pixel),
                                      [=](int i, int j) { return scene::ground_color(x0 + (i + 0.5) * pixel, y1 - (j + 0.5) * pixel); });
  auto mesh = std::make_shared<render::Mesh>();
  const int nx = static_cast<int>(std::lround((x1 - x0) / w.ground_cell)), ny = static_cast<int>(std::lround((y1 - y0) / w.ground_cell));
  const auto vertex = [=](double x, double y, F3& p, F3& n, UV& t) {
    const double g = scene::ground(x, y);
    const double gx = -(scene::ground(x + 0.005, y) - g) / 0.005, gy = -(scene::ground(x, y + 0.005) - g) / 0.005, length = std::sqrt(gx * gx + gy * gy + 1.0);
    p = f3(x, y, g), n = f3(gx / length, gy / length, 1.0 / length), t = uv((x - x0) / (x1 - x0), (y1 - y) / (y1 - y0));
  };
  for (int iy = 0; iy < ny; ++iy) {
    for (int ix = 0; ix < nx; ++ix) {
      const double xa = x0 + ix * w.ground_cell, ya = y0 + iy * w.ground_cell, xb = xa + w.ground_cell, yb = ya + w.ground_cell;
      std::array<F3, 4> p, n;
      std::array<UV, 4> t;
      vertex(xa, ya, p[0], n[0], t[0]), vertex(xb, ya, p[1], n[1], t[1]), vertex(xb, yb, p[2], n[2], t[2]), vertex(xa, yb, p[3], n[3], t[3]);
      quad(*mesh, p, n, t);
    }
  }
  mesh->finish();
  if (w.arena) {  // 경기장: 분리수거 미로와 같은 카펫 (srf-simulator carpet_floor — 실물 사진, 한 장 ≈ 0.6 m 되풀이)
    render::Material carpet = render::solid({0.39F, 0.42F, 0.42F}, 0.02F, 8.0F);
    carpet.texture = srf_simulator::textures::get(srf_simulator::texture_path("carpet_floor"));
    carpet.uv_scale = {static_cast<float>((x1 - x0) / 0.6), static_cast<float>((y1 - y0) / 0.6)};
    return {mesh, render::Pose{}, carpet};
  }
  return {mesh, render::Pose{}, textured(texture)};
}

// 세운 면의 무늬: 가로 = 면을 따라 가는 월드 좌표 (m), 세로 = 높이 (m) — scene::surface_color 와 같은 좌표. 범위 · 화소는 월드가 정한다
struct SideRange {
  double u0, u1, v0, v1;
};
SideRange side_range() {
  const scene::World& w = scene::world();
  return {std::min(w.x0, w.y0), std::max(w.x1, w.y1), -0.05, w.top + 0.05};
}
UV side_uv(double along, double z) {
  const SideRange r = side_range();
  return uv((along - r.u0) / (r.u1 - r.u0), (r.v1 - z) / (r.v1 - r.v0));
}

std::shared_ptr<const render::Texture> side_texture(scene::Tex tex) {
  static std::map<scene::Tex, std::shared_ptr<const render::Texture>> cache;
  auto& texture = cache[tex];
  if (!texture) {
    const SideRange r = side_range();
    const double texel = scene::world().side_texel;
    texture = bake(static_cast<int>((r.u1 - r.u0) / texel), static_cast<int>((r.v1 - r.v0) / texel),
                   [=](int i, int j) { return scene::surface_color(tex, r.u0 + (i + 0.5) * texel, r.v1 - (j + 0.5) * texel); });
  }
  return texture;
}

render::Instance box(const scene::Box& b) {
  auto mesh = std::make_shared<render::Mesh>();
  const double x0 = b.x - b.hx, x1 = b.x + b.hx, y0 = b.y - b.hy, y1 = b.y + b.hy, h = b.h, z0 = b.base;
  const auto face = [&](const std::array<std::array<double, 3>, 4>& c, const std::array<double, 3>& normal, int along) {  // along: 무늬의 가로가 x (0) 인가 y (1) 인가
    std::array<F3, 4> p, n;
    std::array<UV, 4> t;
    for (int k = 0; k < 4; ++k) p[k] = f3(c[k][0], c[k][1], c[k][2]), n[k] = f3(normal[0], normal[1], normal[2]), t[k] = side_uv(c[k][along], normal[2] > 0.5 ? 0.02 : c[k][2]);
    quad(*mesh, p, n, t);
  };
  face({{{x1, y0, z0}, {x1, y1, z0}, {x1, y1, h}, {x1, y0, h}}}, {1, 0, 0}, 1);
  face({{{x0, y1, z0}, {x0, y0, z0}, {x0, y0, h}, {x0, y1, h}}}, {-1, 0, 0}, 1);
  face({{{x1, y1, z0}, {x0, y1, z0}, {x0, y1, h}, {x1, y1, h}}}, {0, 1, 0}, 0);
  face({{{x0, y0, z0}, {x1, y0, z0}, {x1, y0, h}, {x0, y0, h}}}, {0, -1, 0}, 0);
  face({{{x0, y0, h}, {x1, y0, h}, {x1, y1, h}, {x0, y1, h}}}, {0, 0, 1}, 0);  // 윗면: 옆면 아랫단의 색
  if (z0 > 0) face({{{x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, {x0, y0, z0}}}, {0, 0, -1}, 0);  // 떠 있으면 밑면도
  mesh->finish();
  return {mesh, render::Pose{}, textured(side_texture(b.tex))};
}

render::Instance cylinder(const scene::Cylinder& c) {
  // 옆면의 무늬: 가로 = 각 × 반지름 (m, -πr ~ πr), 세로 = 높이. 2 mm 화소
  constexpr double kMargin = 0.01, kFine = 0.002;
  const double v0 = -kMargin, v1 = c.h + kMargin;
  const int width = std::max(8, static_cast<int>(2 * kPi * c.r / kFine)), height = std::max(8, static_cast<int>((v1 - v0) / kFine));
  const auto texture = bake(width, height, [&](int i, int j) {
    return scene::surface_color(c.tex, (-kPi + (i + 0.5) / width * 2 * kPi) * c.r, v1 - (j + 0.5) / height * (v1 - v0));
  });
  const auto at = [&](double angle, double z) { return uv((angle + kPi) / (2 * kPi), (v1 - z) / (v1 - v0)); };
  auto mesh = std::make_shared<render::Mesh>();
  constexpr int kSegments = 48;
  for (int k = 0; k < kSegments; ++k) {
    const double a0 = -kPi + 2 * kPi * k / kSegments, a1 = -kPi + 2 * kPi * (k + 1) / kSegments;
    const double c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
    quad(*mesh, {f3(c.x + c.r * c0, c.y + c.r * s0, 0), f3(c.x + c.r * c1, c.y + c.r * s1, 0), f3(c.x + c.r * c1, c.y + c.r * s1, c.h), f3(c.x + c.r * c0, c.y + c.r * s0, c.h)},
         {f3(c0, s0, 0), f3(c1, s1, 0), f3(c1, s1, 0), f3(c0, s0, 0)}, {at(a0, 0), at(a1, 0), at(a1, c.h), at(a0, c.h)});
    const F3 up = f3(0, 0, 1);  // 윗면: 옆면 맨 아래 가운데의 색 한 가지
    mesh->add({f3(c.x, c.y, c.h), f3(c.x + c.r * c0, c.y + c.r * s0, c.h), f3(c.x + c.r * c1, c.y + c.r * s1, c.h)}, {up, up, up}, {at(0, 0), at(0, 0), at(0, 0)});
  }
  mesh->finish();
  return {mesh, render::Pose{}, textured(texture)};
}

// 열기구 풍선: 가운데가 원점인 공 (pose 가 자리를 준다). 위도 · 경도 격자. 무늬 (가로 = 경도, 세로 = 위도) 는 scene::balloon_color 와 같다
render::Instance balloon(const scene::Balloon& b) {
  constexpr int kAround = 48, kUp = 24;
  const auto texture = bake(256, 128, [](int i, int j) { return scene::balloon_color(-kPi + (i + 0.5) / 256 * 2 * kPi, kPi / 2 - (j + 0.5) / 128 * kPi); });
  auto mesh = std::make_shared<render::Mesh>();
  const auto at = [&](int i, int j, F3& p, F3& n, UV& t) {
    const double azimuth = -kPi + 2 * kPi * i / kAround, elevation = -kPi / 2 + kPi * j / kUp;
    const double nx = std::cos(elevation) * std::cos(azimuth), ny = std::cos(elevation) * std::sin(azimuth), nz = std::sin(elevation);
    p = f3(b.r * nx, b.r * ny, b.r * nz), n = f3(nx, ny, nz), t = uv(static_cast<double>(i) / kAround, 1.0 - static_cast<double>(j) / kUp);
  };
  for (int j = 0; j < kUp; ++j) {
    for (int i = 0; i < kAround; ++i) {
      std::array<F3, 4> p, n;
      std::array<UV, 4> t;
      at(i, j, p[0], n[0], t[0]), at(i + 1, j, p[1], n[1], t[1]), at(i + 1, j + 1, p[2], n[2], t[2]), at(i, j + 1, p[3], n[3], t[3]);
      quad(*mesh, p, n, t);
    }
  }
  mesh->finish();
  return {mesh, render::Pose{}, textured(texture), kBalloonId};
}

// 박공지붕: 비탈 둘 (기와 — 세로 = 처마에서 비탈을 따라 올라간 길이) 과 박공 둘 (집 벽 무늬). scene::cast 의 지붕과 같은 모양 · 무늬
void roof(const scene::Roof& r, std::vector<render::Instance>& instances) {
  const double x0 = r.x - r.hx, x1 = r.x + r.hx, y0 = r.y - r.hy, y1 = r.y + r.hy, top = r.base + r.rise, length = std::sqrt(r.hy * r.hy + r.rise * r.rise);
  auto slopes = std::make_shared<render::Mesh>();
  const F3 north = f3(0, r.rise / length, r.hy / length), south = f3(0, -r.rise / length, r.hy / length);
  quad(*slopes, {f3(x1, y1, r.base), f3(x0, y1, r.base), f3(x0, r.y, top), f3(x1, r.y, top)}, {north, north, north, north},
       {side_uv(x1, 0), side_uv(x0, 0), side_uv(x0, length), side_uv(x1, length)});
  quad(*slopes, {f3(x0, y0, r.base), f3(x1, y0, r.base), f3(x1, r.y, top), f3(x0, r.y, top)}, {south, south, south, south},
       {side_uv(x0, 0), side_uv(x1, 0), side_uv(x1, length), side_uv(x0, length)});
  slopes->finish();
  instances.push_back({slopes, render::Pose{}, textured(side_texture(r.tex))});
  auto gables = std::make_shared<render::Mesh>();
  const F3 east = f3(1, 0, 0), west = f3(-1, 0, 0);
  gables->add({f3(x1, y0, r.base), f3(x1, y1, r.base), f3(x1, r.y, top)}, {east, east, east}, {side_uv(y0, r.base), side_uv(y1, r.base), side_uv(r.y, top)});
  gables->add({f3(x0, y1, r.base), f3(x0, y0, r.base), f3(x0, r.y, top)}, {west, west, west}, {side_uv(y1, r.base), side_uv(y0, r.base), side_uv(r.y, top)});
  gables->finish();
  instances.push_back({gables, render::Pose{}, textured(side_texture(scene::Tex::Plaster))});
}
}  // namespace

std::vector<render::Instance> build_world_instances() {
  std::vector<render::Instance> instances{terrain()};
  for (const auto& b : scene::world().boxes) {
    if (scene::world().arena) break;  // 경기장 벽은 아크릴 벽판 물체 (srf-simulator AcrylicWall) 가 그린다 — MultiControlWorld
    if (b.base <= 0) instances.push_back(box(b));  // 떠 있는 상자 (열기구 바구니) 는 build_balloon_instances 가
  }
  for (const auto& c : scene::world().cylinders) instances.push_back(cylinder(c));
  for (const auto& r : scene::world().roofs) roof(r, instances);
  return instances;
}

}  // namespace multi_control::sim

namespace multi_control::sim {

std::vector<render::Instance> build_balloon_instances() {
  std::vector<render::Instance> parts;
  if (scene::world().balloons.empty()) return parts;
  const scene::Balloon& b = scene::world().balloons.front();
  parts.push_back(balloon(b));
  for (scene::Box basket : scene::world().boxes) {  // 바구니도 풍선 가운데 기준으로 (id 없음 — 집는 것은 풍선)
    if (basket.base <= 0) continue;
    basket.x -= b.x, basket.y -= b.y, basket.base -= b.z, basket.h -= b.z;
    parts.push_back(box(basket));
  }
  return parts;
}

void place_balloon(std::vector<render::Instance>& parts) {
  if (scene::world().balloons.empty()) return;
  const scene::Balloon& b = scene::world().balloons.front();
  for (auto& part : parts) part.pose = render::Pose::translation(b.x, b.y, b.z);
}

}  // namespace multi_control::sim
