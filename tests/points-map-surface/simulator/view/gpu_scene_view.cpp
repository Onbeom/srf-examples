#include "view/gpu_scene_view.hpp"

#include <QFont>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QOpenGLShaderProgram>
#include <QPainter>
#include <QTime>
#include <QSurfaceFormat>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <utility>

#include "view/scene_view.hpp"

#include "srf_engine/msgs.hpp"
#include "srf_engine/node.hpp"
#include "srf_engine/qos.hpp"

namespace points_map_surface::sim {

namespace {

constexpr double kPi = 3.14159265358979323846;

const char* kVertexShader = R"GLSL(
#version 120
attribute vec3 a_position;
attribute vec3 a_normal;
attribute vec2 a_uv;
uniform mat4 u_view_projection;
uniform mat4 u_model;
uniform vec2 u_uv_scale;
uniform vec2 u_uv_offset;
uniform float u_depth_bias;
varying vec3 v_world;
varying vec3 v_normal;
varying vec2 v_uv;
void main() {
  vec4 world = u_model * vec4(a_position, 1.0);
  v_world = world.xyz;
  v_normal = mat3(u_model[0].xyz, u_model[1].xyz, u_model[2].xyz) * a_normal;
  v_uv = a_uv * u_uv_scale + u_uv_offset;
  gl_Position = u_view_projection * world;
  // 접지 데칼은 바닥과 거의 같은 평면 → clip-space에서 카메라 쪽으로 살짝 당겨 z-fighting을 없앤다.
  gl_Position.z -= u_depth_bias * gl_Position.w;
}
)GLSL";

const char* kFragmentShader = R"GLSL(
#version 120
varying vec3 v_world;
varying vec3 v_normal;
varying vec2 v_uv;
uniform vec3 u_eye;
uniform vec3 u_color;
uniform float u_opacity;
uniform float u_specular;
uniform float u_shininess;
uniform float u_emissive;
uniform bool u_has_texture;
uniform sampler2D u_texture;
uniform vec3 u_sky;
uniform vec3 u_ground;
uniform vec3 u_key_direction;
uniform vec3 u_fill_direction;
uniform float u_key;
uniform float u_fill;
void main() {
  vec4 texel = u_has_texture ? texture2D(u_texture, v_uv) : vec4(1.0);
  vec3 base = u_color * texel.rgb;
  vec3 n = normalize(v_normal);
  if (!gl_FrontFacing) {
    n = -n;
  }
  vec3 view = normalize(u_eye - v_world);
  vec3 key_dir = normalize(-u_key_direction);
  vec3 fill_dir = normalize(-u_fill_direction);
  float key = max(dot(n, key_dir), 0.0);
  float fill = max(dot(n, fill_dir), 0.0);
  float up = clamp(n.z * 0.5 + 0.5, 0.0, 1.0);
  vec3 ambient = mix(u_ground, u_sky, up);
  float spec = pow(max(dot(n, normalize(key_dir + view)), 0.0), max(u_shininess, 1.0)) * u_specular;
  spec += pow(max(dot(n, normalize(fill_dir + view)), 0.0), max(u_shininess, 1.0)) * u_specular * 0.35;
  vec3 rgb = base * (ambient + u_key * key + u_fill * fill) + vec3(spec);
  rgb = mix(rgb, base, clamp(u_emissive, 0.0, 1.0));
  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), clamp(u_opacity * texel.a, 0.0, 1.0));
}
)GLSL";

// 점 묶음: 점 하나 = 화면 정사각형, 크기는 실제 크기 (m) × 초점 거리 / 깊이
const char* kPointVertexShader = R"GLSL(
#version 120
attribute vec3 a_position;
attribute vec3 a_color;
uniform mat4 u_view_projection;
uniform mat4 u_model;
uniform float u_point_scale;
varying vec3 v_color;
void main() {
  gl_Position = u_view_projection * (u_model * vec4(a_position, 1.0));
  gl_PointSize = max(1.0, u_point_scale / max(gl_Position.w, 0.01));
  v_color = a_color;
}
)GLSL";

const char* kPointFragmentShader = R"GLSL(
#version 120
varying vec3 v_color;
void main() { gl_FragColor = vec4(v_color, 1.0); }
)GLSL";

}  // namespace

GpuSceneView::GpuSceneView(SharedScene& scene, srf_simulator::SnapshotStore& snapshots, srf_engine::Node& node,
                                   std::string teleop_topic, QWidget* parent)
    : QOpenGLWidget(parent), scene_(scene), snapshots_(snapshots), node_(node),
      teleop_topic_(std::move(teleop_topic)) {
  distance_ = scene_.view_distance;
  QSurfaceFormat format = this->format();
  format.setVersion(2, 1);
  format.setProfile(QSurfaceFormat::NoProfile);
  format.setDepthBufferSize(24);
  format.setSamples(4);
  setFormat(format);

  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(480, 320);

  auto* repaint = new QTimer(this);
  connect(repaint, &QTimer::timeout, this, [this] { update(); });
  repaint->start(16);  // GPU: 60 fps 목표
  teleop_timer_ = new QTimer(this);
  connect(teleop_timer_, &QTimer::timeout, this, [this] { publish_teleop(); });
  teleop_timer_->start(50);
  fps_clock_.start();
}

GpuSceneView::~GpuSceneView() {
  if (context() == nullptr) {
    return;
  }
  makeCurrent();
  for (const auto& [mesh, buffer] : meshes_) {
    (void)mesh;
    if (buffer.vbo != 0) {
      glDeleteBuffers(1, &buffer.vbo);
    }
  }
  for (const auto& [set, gpu] : points_) {
    (void)set;
    if (gpu.vbo != 0) glDeleteBuffers(1, &gpu.vbo);
  }
  for (const auto& [texture, gpu] : textures_) {
    (void)texture;
    if (gpu.id != 0) {
      glDeleteTextures(1, &gpu.id);
    }
  }
  for (const auto& [texture, gpu] : decal_textures_) {
    (void)texture;
    if (gpu.id != 0) {
      glDeleteTextures(1, &gpu.id);
    }
  }
  program_.reset();
  doneCurrent();
}

void GpuSceneView::reset_camera() {
  yaw_ = 0.35;
  pitch_ = 0.55;
  distance_ = scene_.view_distance;
  follow_ = true;
  update();
}

void GpuSceneView::initializeGL() {
  initializeOpenGLFunctions();
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDisable(GL_CULL_FACE);
  glEnable(GL_MULTISAMPLE);
  glClearColor(lighting_.background[0], lighting_.background[1], lighting_.background[2], 1.0F);

  program_ = std::make_unique<QOpenGLShaderProgram>();
  program_->addShaderFromSourceCode(QOpenGLShader::Vertex, kVertexShader);
  program_->addShaderFromSourceCode(QOpenGLShader::Fragment, kFragmentShader);
  program_->bindAttributeLocation("a_position", 0);
  program_->bindAttributeLocation("a_normal", 1);
  program_->bindAttributeLocation("a_uv", 2);
  if (!program_->link()) {
    std::fprintf(stderr, "[gpu view] shader link 실패: %s\n", program_->log().toUtf8().constData());
    program_.reset();
    return;
  }
  u_view_projection_ = program_->uniformLocation("u_view_projection");
  u_model_ = program_->uniformLocation("u_model");
  u_eye_ = program_->uniformLocation("u_eye");
  u_color_ = program_->uniformLocation("u_color");
  u_opacity_ = program_->uniformLocation("u_opacity");
  u_specular_ = program_->uniformLocation("u_specular");
  u_shininess_ = program_->uniformLocation("u_shininess");
  u_emissive_ = program_->uniformLocation("u_emissive");
  u_has_texture_ = program_->uniformLocation("u_has_texture");
  u_texture_ = program_->uniformLocation("u_texture");
  u_uv_scale_ = program_->uniformLocation("u_uv_scale");
  u_uv_offset_ = program_->uniformLocation("u_uv_offset");
  u_depth_bias_ = program_->uniformLocation("u_depth_bias");
  u_sky_ = program_->uniformLocation("u_sky");
  u_ground_ = program_->uniformLocation("u_ground");
  u_key_direction_ = program_->uniformLocation("u_key_direction");
  u_fill_direction_ = program_->uniformLocation("u_fill_direction");
  u_key_ = program_->uniformLocation("u_key");
  u_fill_ = program_->uniformLocation("u_fill");

  point_program_ = std::make_unique<QOpenGLShaderProgram>();
  point_program_->addShaderFromSourceCode(QOpenGLShader::Vertex, kPointVertexShader);
  point_program_->addShaderFromSourceCode(QOpenGLShader::Fragment, kPointFragmentShader);
  point_program_->bindAttributeLocation("a_position", 0);
  point_program_->bindAttributeLocation("a_color", 1);
  if (!point_program_->link()) {
    std::fprintf(stderr, "[gpu view] point shader link 실패: %s\n", point_program_->log().toUtf8().constData());
    point_program_.reset();
  }
}

void GpuSceneView::draw_points(const render::Instance& instance, const QMatrix4x4& view_projection) {
  const render::PointSet& set = *instance.points;
  auto found = points_.find(&set);
  if (found == points_.end()) {  // 첫 사용: 위치 · 색을 GPU 버퍼로 (점마다 float 6 개)
    std::vector<float> data;
    data.reserve(set.positions.size() * 6);
    for (std::size_t i = 0; i < set.positions.size(); ++i) {
      const auto& p = set.positions[i];
      const auto c = i < set.colors.size() ? set.colors[i] : std::array<std::uint8_t, 3>{160, 160, 160};
      data.insert(data.end(), {p.x, p.y, p.z, c[0] / 255.0F, c[1] / 255.0F, c[2] / 255.0F});
    }
    GpuPoints gpu;
    gpu.keep = instance.points;
    gpu.count = static_cast<int>(set.positions.size());
    glGenBuffers(1, &gpu.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.size() * sizeof(float)), data.data(), GL_STATIC_DRAW);
    found = points_.emplace(&set, gpu).first;
  }
  if (found->second.vbo == 0 || found->second.count <= 0) return;
  QMatrix4x4 model;
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) model(r, c) = static_cast<float>(instance.pose.r[r][c]);
  }
  model(0, 3) = static_cast<float>(instance.pose.t.x);
  model(1, 3) = static_cast<float>(instance.pose.t.y);
  model(2, 3) = static_cast<float>(instance.pose.t.z);
  point_program_->setUniformValue("u_view_projection", view_projection);
  point_program_->setUniformValue("u_model", model);
  point_program_->setUniformValue("u_point_scale", static_cast<float>(set.size * camera_.fy * devicePixelRatioF()));
  glBindBuffer(GL_ARRAY_BUFFER, found->second.vbo);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<const void*>(3 * sizeof(float)));
  glDrawArrays(set.lines ? GL_LINES : GL_POINTS, 0, found->second.count);
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

render::Camera GpuSceneView::make_camera(int width, int height) const {
  render::Camera camera;
  camera.width = width;
  camera.height = height;
  camera.set_fov(60.0 * kPi / 180.0);
  camera.near = 0.02;
  const render::Vec3 eye{target_.x - distance_ * std::cos(pitch_) * std::cos(yaw_),
                         target_.y - distance_ * std::cos(pitch_) * std::sin(yaw_),
                         target_.z + distance_ * std::sin(pitch_)};
  camera.world_from_optical = render::Pose::scale_free_look(eye, target_);
  return camera;
}

QMatrix4x4 GpuSceneView::view_projection(const render::Camera& camera, int width, int height) const {
  const double w = std::max(1, width);
  const double h = std::max(1, height);
  QMatrix4x4 projection;
  projection.setToIdentity();
  projection(0, 0) = static_cast<float>(2.0 * camera.fx / w);
  projection(0, 2) = static_cast<float>(2.0 * camera.cx / w - 1.0);
  projection(1, 1) = static_cast<float>(-2.0 * camera.fy / h);
  projection(1, 2) = static_cast<float>(1.0 - 2.0 * camera.cy / h);
  projection(2, 2) = static_cast<float>((camera.far + camera.near) / (camera.far - camera.near));
  projection(2, 3) = static_cast<float>(-2.0 * camera.far * camera.near / (camera.far - camera.near));
  projection(3, 2) = 1.0F;
  projection(3, 3) = 0.0F;

  // 광학 프레임(+z 앞, +y 아래) → GL. view = optical_from_world.
  const render::Pose view = camera.world_from_optical.inverse();
  QMatrix4x4 view_matrix;
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      view_matrix(r, c) = static_cast<float>(view.r[r][c]);
    }
    view_matrix(r, 3) = static_cast<float>(r == 0 ? view.t.x : (r == 1 ? view.t.y : view.t.z));
  }
  view_matrix(3, 0) = view_matrix(3, 1) = view_matrix(3, 2) = 0.0F;
  view_matrix(3, 3) = 1.0F;
  return projection * view_matrix;
}

unsigned GpuSceneView::mesh_buffer(const std::shared_ptr<const render::Mesh>& mesh_ptr) {
  const render::Mesh& mesh = *mesh_ptr;
  if (const auto found = meshes_.find(&mesh); found != meshes_.end()) {
    return found->second.vbo;
  }
  std::vector<float> data;
  data.reserve(mesh.positions.size() * 3 * 8);
  const bool has_normals = mesh.normals.size() == mesh.positions.size();
  const bool has_uvs = mesh.uvs.size() == mesh.positions.size();
  for (std::size_t i = 0; i < mesh.positions.size(); ++i) {
    const auto& p = mesh.positions[i];
    render::F3 face{0, 0, 1};
    if (!has_normals) {
      const render::F3 e1{p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z};
      const render::F3 e2{p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z};
      face = {e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
      const float len = std::sqrt(face.x * face.x + face.y * face.y + face.z * face.z);
      if (len > 1e-8F) {
        face = {face.x / len, face.y / len, face.z / len};
      }
    }
    for (int k = 0; k < 3; ++k) {
      const render::F3 n = has_normals ? mesh.normals[i][k] : face;
      const render::UV uv = has_uvs ? mesh.uvs[i][k] : render::UV{0.0F, 0.0F};
      data.insert(data.end(), {p[k].x, p[k].y, p[k].z, n.x, n.y, n.z, uv.u, uv.v});
    }
  }
  GpuMesh gpu;
  gpu.keep = mesh_ptr;
  gpu.vertices = static_cast<int>(mesh.positions.size() * 3);
  glGenBuffers(1, &gpu.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.size() * sizeof(float)), data.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  meshes_.emplace(&mesh, gpu);
  return gpu.vbo;
}

unsigned GpuSceneView::texture_id(const std::shared_ptr<const render::Texture>& texture_ptr, bool decal) {
  const render::Texture& texture = *texture_ptr;
  auto& cache = decal ? decal_textures_ : textures_;
  if (const auto found = cache.find(&texture); found != cache.end()) {
    return found->second.id;
  }
  GpuTexture gpu;
  gpu.keep = texture_ptr;
  glGenTextures(1, &gpu.id);
  glBindTexture(GL_TEXTURE_2D, gpu.id);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texture.width, texture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               texture.rgba.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  if (decal) {
    // 그림자 데칼: 밉맵 LOD 흔들림이 깜빡임을 만들므로 밉맵 없이.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  } else {
    // 일반 텍스처: 밉맵 + 이방성 필터로 바닥/매트의 반짝임(aliasing)을 줄인다.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    GLfloat max_aniso = 1.0F;
    glGetFloatv(0x84FF, &max_aniso);  // GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
    if (max_aniso > 1.0F) {
      glTexParameterf(GL_TEXTURE_2D, 0x84FE, std::min(8.0F, max_aniso));  // GL_TEXTURE_MAX_ANISOTROPY_EXT
    }
  }
  glBindTexture(GL_TEXTURE_2D, 0);
  cache.emplace(&texture, gpu);
  return gpu.id;
}

void GpuSceneView::draw_instance(const render::Instance& instance) {
  const auto found = meshes_.find(instance.mesh.get());
  if (found == meshes_.end() || found->second.vbo == 0 || found->second.vertices <= 0) {
    return;
  }
  const render::Pose& pose = instance.pose;
  QMatrix4x4 model;
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      model(r, c) = static_cast<float>(pose.r[r][c]);
    }
  }
  model(0, 3) = static_cast<float>(pose.t.x);
  model(1, 3) = static_cast<float>(pose.t.y);
  model(2, 3) = static_cast<float>(pose.t.z);
  model(3, 0) = model(3, 1) = model(3, 2) = 0.0F;
  model(3, 3) = 1.0F;

  const render::Material& material = instance.material;
  // Multiply 데칼(그림자)은 조명·스페큘러를 받으면 회색으로 뜨고 깜빡인다 → 검정 알파만 쓴다.
  const bool decal = material.blend == render::Blend::Multiply;
  glUniformMatrix4fv(u_model_, 1, GL_FALSE, model.constData());
  glUniform3f(u_color_, material.color[0], material.color[1], material.color[2]);
  glUniform1f(u_opacity_, material.opacity);
  glUniform1f(u_specular_, decal ? 0.0F : material.specular);
  glUniform1f(u_shininess_, material.shininess);
  glUniform1f(u_emissive_, decal ? 1.0F : material.emissive);
  glUniform2f(u_uv_scale_, material.uv_scale[0], material.uv_scale[1]);
  glUniform2f(u_uv_offset_, material.uv_offset[0], material.uv_offset[1]);
  glUniform1f(u_depth_bias_, 0.0F);  // 데칼은 polygon offset으로만 (clip-space bias는 너무 크면 로봇과 교차한다)

  unsigned texture = 0;
  if (material.texture) {
    texture = texture_id(material.texture, decal);
  }
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture);
  glUniform1i(u_texture_, 0);
  glUniform1i(u_has_texture_, texture != 0 ? 1 : 0);

  glBindBuffer(GL_ARRAY_BUFFER, found->second.vbo);
  const GLsizei stride = static_cast<GLsizei>(8 * sizeof(float));
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(3 * sizeof(float)));
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(6 * sizeof(float)));
  glDrawArrays(GL_TRIANGLES, 0, found->second.vertices);
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glDisableVertexAttribArray(2);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GpuSceneView::paintGL() {
  const auto snapshot = snapshots_.latest();
  if (follow_ && snapshot) {
    target_.x = snapshot->robot_pose.x;
    target_.y = snapshot->robot_pose.y;
  }
  {
    std::lock_guard<std::mutex> lock(scene_.mutex);
    instances_ = scene_.instances;
    labels_ = scene_.labels;
  }
  // 장면에서 빠진 형상 · 텍스처의 GPU 버퍼를 놓는다: 캐시만 붙들고 있으면 (use_count 1) 이제 아무도 안 쓴다.
  //   계속 새로 만드는 장면 (다시 놓은 물품, object-detector 의 복셀) 이 GPU 메모리를 끝없이 늘리지 않게. 놓은 뒤엔 주소가 재사용돼도 옛 버퍼가 나오지 않는다
  for (auto it = meshes_.begin(); it != meshes_.end();) {
    if (it->second.keep.use_count() == 1) {
      if (it->second.vbo != 0) glDeleteBuffers(1, &it->second.vbo);
      it = meshes_.erase(it);
    } else {
      ++it;
    }
  }
  for (auto it = points_.begin(); it != points_.end();) {
    if (it->second.keep.use_count() == 1) {
      if (it->second.vbo != 0) glDeleteBuffers(1, &it->second.vbo);
      it = points_.erase(it);
    } else {
      ++it;
    }
  }
  for (auto* cache : {&textures_, &decal_textures_}) {
    for (auto it = cache->begin(); it != cache->end();) {
      if (it->second.keep.use_count() == 1) {
        if (it->second.id != 0) glDeleteTextures(1, &it->second.id);
        it = cache->erase(it);
      } else {
        ++it;
      }
    }
  }
  const int w = std::max(1, width());
  const int h = std::max(1, height());
  camera_ = make_camera(w, h);
  const QMatrix4x4 vp = view_projection(camera_, w, h);

  QPainter painter(this);
  painter.beginNativePainting();
  // QPainter가 프레임마다 GL 상태를 바꾼다. 깊이 테스트를 여기서 다시 켜야
  // 앞의 물체가 뒤의 물체를 가린다 (로봇이 작업자 몸을 뚫고 보이던 문제).
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  const double dpr = devicePixelRatioF();
  glViewport(0, 0, static_cast<GLsizei>(w * dpr), static_cast<GLsizei>(h * dpr));
  glClearColor(lighting_.background[0], lighting_.background[1], lighting_.background[2], 1.0F);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  if (program_ && program_->isLinked()) {
    program_->bind();
    glUniformMatrix4fv(u_view_projection_, 1, GL_FALSE, vp.constData());
    const render::Vec3 eye = camera_.world_from_optical.t;
    glUniform3f(u_eye_, static_cast<float>(eye.x), static_cast<float>(eye.y), static_cast<float>(eye.z));
    glUniform3f(u_sky_, lighting_.sky[0], lighting_.sky[1], lighting_.sky[2]);
    glUniform3f(u_ground_, lighting_.ground[0], lighting_.ground[1], lighting_.ground[2]);
    glUniform3f(u_key_direction_, static_cast<float>(lighting_.key_direction.x),
                static_cast<float>(lighting_.key_direction.y), static_cast<float>(lighting_.key_direction.z));
    glUniform3f(u_fill_direction_, static_cast<float>(lighting_.fill_direction.x),
                static_cast<float>(lighting_.fill_direction.y), static_cast<float>(lighting_.fill_direction.z));
    glUniform1f(u_key_, lighting_.key);
    glUniform1f(u_fill_, lighting_.fill);

    // 진실 화면은 불투명(opaque)만 그린다. 반투명 그림자·유리·비닐을 섞으면
    // 겹친 부분이 비쳐 보여 형상이 헷갈린다. 가려진 부분은 카메라를 돌려 본다.
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    std::vector<const render::Instance*> see_through;
    for (const auto& instance : instances_) {
      if (!instance.mesh || instance.material.blend == render::Blend::Multiply) {
        continue;
      }
      // 첫 사용이면 여기서 GPU 버퍼를 만든다.
      if (meshes_.find(instance.mesh.get()) == meshes_.end()) {
        mesh_buffer(instance.mesh);
      }
      if (instance.material.see_through && instance.material.blend == render::Blend::Alpha) {
        see_through.push_back(&instance);  // 불투명을 다 그린 뒤 먼 것부터 섞는다
        continue;
      }
      draw_instance(instance);
    }
    if (!see_through.empty()) {  // 투명 PET 병 (뒤가 비친다)
      std::sort(see_through.begin(), see_through.end(), [&](const render::Instance* a, const render::Instance* b) {
        const auto d2 = [&](const render::Instance* i) {
          const double dx = i->pose.t.x - eye.x, dy = i->pose.t.y - eye.y, dz = i->pose.t.z - eye.z;
          return dx * dx + dy * dy + dz * dz;
        };
        return d2(a) > d2(b);
      });
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      glDepthMask(GL_FALSE);
      for (const auto* instance : see_through) draw_instance(*instance);
      glDepthMask(GL_TRUE);
      glDisable(GL_BLEND);
    }
    program_->release();
    if (point_program_) {  // 점 묶음 (불투명, 깊이 비교는 메시와 같이)
      point_program_->bind();
      glEnable(0x8642);  // GL_VERTEX_PROGRAM_POINT_SIZE: 셰이더가 정한 점 크기
      for (const auto& instance : instances_)
        if (instance.points) draw_points(instance, vp);
      glDisable(0x8642);
      point_program_->release();
    }
  }
  glDisable(GL_DEPTH_TEST);  // 아래 QPainter 2D 덧그림은 깊이와 상관없이
  painter.endNativePainting();

  // 라이다 (진실, 잡음 없음)
  if (scene_.lidar && show_scan_ && snapshot && !snapshot->scan_ranges.empty()) {
    const render::Pose optical_from_world = camera_.world_from_optical.inverse();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 70, 70, 210));
    const auto& pose = snapshot->scan_pose;
    const std::size_t beams = snapshot->scan_ranges.size();
    for (std::size_t i = 0; i < beams; ++i) {
      const float r = snapshot->scan_ranges[i];
      if (!std::isfinite(r) || r <= 0.0F) {
        continue;
      }
      const double a = pose.theta + 2 * kPi * static_cast<double>(i) / static_cast<double>(beams);
      const render::Vec3 p = optical_from_world.apply({pose.x + r * std::cos(a), pose.y + r * std::sin(a), 0.122});
      if (p.z < 0.05) {
        continue;
      }
      painter.drawEllipse(QPointF(camera_.fx * p.x / p.z + camera_.cx, camera_.fy * p.y / p.z + camera_.cy), 2.0, 2.0);
    }
  }

  // 3D 자리 글 (상자 종류): 검은 바탕에 노란 글
  if (!labels_.empty()) {
    const render::Pose optical_from_world = camera_.world_from_optical.inverse();
    QFont font = painter.font();
    font.setBold(true);
    painter.setFont(font);
    const QFontMetrics metrics(font);
    for (const auto& label : labels_) {
      const render::Vec3 p = optical_from_world.apply(label.at);
      if (p.z < 0.05) continue;
      const QString text = QString::fromStdString(label.text);
      const QPointF at(camera_.fx * p.x / p.z + camera_.cx, camera_.fy * p.y / p.z + camera_.cy);
      QRectF box = metrics.boundingRect(text);
      box.adjust(-4, -2, 4, 2);
      box.moveCenter(at);
      painter.fillRect(box, QColor(0, 0, 0, 190));
      painter.setPen(QColor(255, 210, 40));
      painter.drawText(box, Qt::AlignCenter, text);
    }
  }

  // HUD
  ++frames_;
  if (fps_clock_.elapsed() > 1000) {
    fps_ = frames_ * 1000.0 / static_cast<double>(fps_clock_.restart());
    frames_ = 0;
  }
  if (snapshot) {
    const auto now = std::chrono::steady_clock::now();
    if (last_speed_wall_ == std::chrono::steady_clock::time_point{}) {
      last_speed_wall_ = now;
      last_speed_time_ = snapshot->time;
    }
    const double wall = std::chrono::duration<double>(now - last_speed_wall_).count();
    if (wall >= 0.5) {
      real_speed_ = (snapshot->time - last_speed_time_) / wall;
      last_speed_time_ = snapshot->time;
      last_speed_wall_ = now;
    }
  }
}

void GpuSceneView::resizeGL(int width, int height) {
  glViewport(0, 0, width, height);
}

void GpuSceneView::mousePressEvent(QMouseEvent* event) {
  if (editor_.press(scene_, event, make_camera(width(), height()))) {
    setFocus();
    return;
  }
  last_mouse_ = event->position().toPoint();
  orbiting_ = event->button() == Qt::LeftButton;
  panning_ = event->button() == Qt::RightButton || event->button() == Qt::MiddleButton;
  setFocus();
}

void GpuSceneView::mouseMoveEvent(QMouseEvent* event) {
  if (editor_.move(scene_, event, make_camera(width(), height()))) return;
  const QPoint now = event->position().toPoint();
  const QPoint delta = now - last_mouse_;
  last_mouse_ = now;
  if (orbiting_) {
    yaw_ -= delta.x() * 0.008;
    pitch_ = std::clamp(pitch_ + delta.y() * 0.006, 0.05, 1.5);
  } else if (panning_) {
    follow_ = false;
    const double k = distance_ * 0.0015;
    target_.x += (-std::sin(yaw_) * delta.x() - std::cos(yaw_) * delta.y()) * k;
    target_.y += (std::cos(yaw_) * delta.x() - std::sin(yaw_) * delta.y()) * k;
  }
  update();
}

void GpuSceneView::mouseReleaseEvent(QMouseEvent* event) {
  (void)event;
  if (editor_.release(scene_)) return;
  orbiting_ = panning_ = false;
}

void GpuSceneView::wheelEvent(QWheelEvent* event) {
  if (event->modifiers() & Qt::ShiftModifier) {  // Shift+휠: 보는 점 위 · 아래 (Qt 는 Shift+휠을 가로 휠로 줄 때가 있다)
    const int d = event->angleDelta().y() != 0 ? event->angleDelta().y() : event->angleDelta().x();
    target_.z = std::clamp(target_.z + (d > 0 ? 0.25 : -0.25), -2.0, 15.0);
    update();
    return;
  }
  distance_ = std::clamp(distance_ * std::pow(0.999, event->angleDelta().y()), 0.05, 40.0);  // 5 cm 까지 — object-detector 에서 1 cm 메시를 들여다본다
  update();
}

void GpuSceneView::keyPressEvent(QKeyEvent* event) {
  if (event->isAutoRepeat()) {
    return;
  }
  switch (event->key()) {
    case Qt::Key_F: follow_ = !follow_; break;
    case Qt::Key_PageUp: target_.z = std::min(15.0, target_.z + 0.5); break;  // 보는 점 위 · 아래 (드론 높이를 본다)
    case Qt::Key_PageDown: target_.z = std::max(-2.0, target_.z - 0.5); break;
    case Qt::Key_L: show_scan_ = !show_scan_; break;
    case Qt::Key_C:
      follow_ = false;
      target_ = {0, 0, 0};
      if (const auto snapshot = snapshots_.latest()) {
        target_ = {snapshot->robot_pose.x, snapshot->robot_pose.y, 0.0};
      }
      distance_ = 3.5;
      pitch_ = 0.9;
      break;
    case Qt::Key_Q: teleop_scale_ = std::min(4.0, teleop_scale_ * 1.25); break;
    case Qt::Key_Z: teleop_scale_ = std::max(0.1, teleop_scale_ / 1.25); break;
    default: keys_.insert(event->key());
  }
  update();
}

void GpuSceneView::keyReleaseEvent(QKeyEvent* event) {
  if (!event->isAutoRepeat()) {
    keys_.remove(event->key());
  }
}

void GpuSceneView::focusOutEvent(QFocusEvent* event) {
  (void)event;
  keys_.clear();
}

void GpuSceneView::publish_teleop() {
  const auto held = [this](std::initializer_list<int> keys) {
    return std::any_of(keys.begin(), keys.end(), [this](int key) { return keys_.contains(key); });
  };
  const double forward = (held({Qt::Key_W, Qt::Key_Up}) ? 1.0 : 0.0) - (held({Qt::Key_S, Qt::Key_Down}) ? 1.0 : 0.0);
  const double left = (held({Qt::Key_A, Qt::Key_Left}) ? 1.0 : 0.0) - (held({Qt::Key_D, Qt::Key_Right}) ? 1.0 : 0.0);
  const double linear = 0.26 * teleop_scale_ * forward;
  const double angular = 1.5 * teleop_scale_ * left;
  // 드론: U/O 옆걸음 · I/K 오르내림 (누른 키는 전부 더한다 — W + D = 앞으로 가며 우회전)
  const double side = scene_.holonomic ? 0.26 * teleop_scale_ * ((held({Qt::Key_U}) ? 1.0 : 0.0) - (held({Qt::Key_O}) ? 1.0 : 0.0)) : 0.0;
  const double up = scene_.holonomic ? 0.26 * teleop_scale_ * ((held({Qt::Key_I}) ? 1.0 : 0.0) - (held({Qt::Key_K}) ? 1.0 : 0.0)) : 0.0;
  const double moving = std::abs(linear) + std::abs(angular) + std::abs(side) + std::abs(up);
  if (moving != 0.0 || last_linear_ != 0.0) {  // 멈춘 뒤 0 을 한 번 낸다
    node_.publish(teleop_topic_, srf_engine::msgs::Twist{{linear, side, up}, {0.0, 0.0, angular}}, srf_engine::QOS_COMMAND);
  }
  last_linear_ = moving;  // 직전에 움직였나
  last_angular_ = angular;
}

bool gpu_renderer_available() {
  static const bool available = [] {
    if (qEnvironmentVariable("POINTS_MAP_SURFACE_VIEW").compare("cpu", Qt::CaseInsensitive) == 0) {
      return false;
    }
    QOpenGLContext probe;
    QSurfaceFormat format;
    format.setVersion(2, 1);
    format.setDepthBufferSize(24);
    probe.setFormat(format);
    return probe.create();
  }();
  return available;
}

QWidget* make_scene_view(SharedScene& scene, srf_simulator::SnapshotStore& snapshots, srf_engine::Node& node,
                         std::string teleop_topic, QWidget* parent) {
  if (gpu_renderer_available()) {
    return new GpuSceneView(scene, snapshots, node, std::move(teleop_topic), parent);
  }
  return new SceneView(scene, snapshots, node, std::move(teleop_topic), parent);
}

}  // namespace points_map_surface::sim
