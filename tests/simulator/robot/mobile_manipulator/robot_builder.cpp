#include "robot/mobile_manipulator/robot_builder.hpp"

#include "srf_simulator/objects/solid/texture_path.hpp"

namespace scenario {

using namespace srf_simulator;  // 기본 제공 사무실 물건 (Desk · OfficeChair …) · texture_path

using srf_simulator::RobotVisualType;

mjsBody* RobotBuilder::body(mjsBody* parent, const std::string& name, Vec3 pos, Quat quat) {
  mjsBody* b = mjs_addBody(parent, nullptr);
  mjs_setString(b->name, name.c_str());
  for (int i = 0; i < 3; ++i) b->pos[i] = pos[static_cast<std::size_t>(i)];
  for (int i = 0; i < 4; ++i) b->quat[i] = quat[static_cast<std::size_t>(i)];
  return b;
}

void RobotBuilder::inertial(mjsBody* b, double mass, Vec3 pos, Vec3 diagonal) {
  b->explicitinertial = 1;
  b->mass = mass;
  for (int i = 0; i < 3; ++i) b->ipos[i] = pos[static_cast<std::size_t>(i)], b->inertia[i] = diagonal[static_cast<std::size_t>(i)];
}

mjsGeom* RobotBuilder::geom(mjsBody* b, const std::string& name, mjtGeom type, Vec3 size, Vec3 pos, Quat quat, double mass, const Look& look,
                            bool collides) {
  mjsGeom* g = mjs_addGeom(b, nullptr);
  mjs_setString(g->name, name.c_str());
  g->type = type;
  for (int i = 0; i < 3; ++i) g->size[i] = size[static_cast<std::size_t>(i)], g->pos[i] = pos[static_cast<std::size_t>(i)];
  for (int i = 0; i < 4; ++i) g->quat[i] = quat[static_cast<std::size_t>(i)];
  g->mass = mass < 0.0 ? 0.0 : mass;
  if (mass < 0.0) g->density = 0.0;  // 몸의 관성 (inertial) 이 질량을 정한다
  g->contype = collides ? srf_simulator::kRobotContype : 0;
  g->conaffinity = collides ? srf_simulator::kRobotConaffinity : 0;
  g->group = srf_simulator::kRobotGroup;
  g->friction[0] = 0.9;
  for (int i = 0; i < 3; ++i) g->rgba[i] = static_cast<float>(look.color[static_cast<std::size_t>(i)]);  // 색을 모델에도 (URDF 생성기가 읽는다)
  g->rgba[3] = 1.0F;
  GeomVisual v{name, RobotVisualType::Box, {}, 0.0, 0.0, look};
  if (!look.texture.empty()) v.look.texture = texture_path(look.texture);
  switch (type) {
    case mjGEOM_BOX: v.type = RobotVisualType::Box, v.size = {2 * size[0], 2 * size[1], 2 * size[2]}; break;
    case mjGEOM_CAPSULE: v.type = RobotVisualType::Capsule, v.radius = size[0], v.length = 2 * size[1] + 2 * size[0]; break;
    case mjGEOM_CYLINDER: v.type = RobotVisualType::Cylinder, v.radius = size[0], v.length = 2 * size[1]; break;
    default: v.type = RobotVisualType::Sphere, v.radius = size[0]; break;
  }
  visuals_.push_back(v);
  return g;
}

void RobotBuilder::position_actuator(const std::string& joint, const Motor& motor) {
  mjsActuator* a = mjs_addActuator(spec_, nullptr);
  mjs_setString(a->name, joint.c_str());
  mjs_setString(a->target, joint.c_str());
  a->trntype = mjTRN_JOINT;
  a->gaintype = mjGAIN_FIXED;
  a->biastype = mjBIAS_AFFINE;
  a->gainprm[0] = motor.kp, a->biasprm[1] = -motor.kp, a->biasprm[2] = -motor.kv;
  a->forcelimited = 1;
  a->forcerange[0] = -motor.force, a->forcerange[1] = motor.force;
}

void RobotBuilder::hinge(mjsBody* b, const std::string& name, Vec3 axis, double lower, double upper, double armature, const Motor& motor) {
  mjsJoint* j = mjs_addJoint(b, nullptr);
  mjs_setString(j->name, name.c_str());
  j->type = mjJNT_HINGE;
  for (int i = 0; i < 3; ++i) j->axis[i] = axis[static_cast<std::size_t>(i)];
  j->limited = mjLIMITED_TRUE;
  j->range[0] = lower, j->range[1] = upper;
  j->armature = armature;
  position_actuator(name, motor);
}

void RobotBuilder::slide(mjsBody* b, const std::string& name, Vec3 axis, double lower, double upper, const Motor& motor) {
  mjsJoint* j = mjs_addJoint(b, nullptr);
  mjs_setString(j->name, name.c_str());
  j->type = mjJNT_SLIDE;
  for (int i = 0; i < 3; ++i) j->axis[i] = axis[static_cast<std::size_t>(i)];
  j->limited = mjLIMITED_TRUE;
  j->range[0] = lower, j->range[1] = upper;
  j->armature = 0.005;
  j->damping = 2.0;
  position_actuator(name, motor);
}

void RobotBuilder::wheel(mjsBody* b, const std::string& name, Vec3 axis, double gain, double force) {
  mjsJoint* j = mjs_addJoint(b, nullptr);
  mjs_setString(j->name, name.c_str());
  j->type = mjJNT_HINGE;
  for (int i = 0; i < 3; ++i) j->axis[i] = axis[static_cast<std::size_t>(i)];
  j->armature = 0.01;
  j->damping = 0.05;
  mjsActuator* a = mjs_addActuator(spec_, nullptr);
  mjs_setString(a->name, name.c_str());
  mjs_setString(a->target, name.c_str());
  a->trntype = mjTRN_JOINT;
  a->gaintype = mjGAIN_FIXED;
  a->biastype = mjBIAS_AFFINE;
  a->gainprm[0] = gain, a->biasprm[2] = -gain;  // kv (목표 속도 − 속도)
  a->forcelimited = 1;
  a->forcerange[0] = -force, a->forcerange[1] = force;
}

mjsSite* RobotBuilder::site(mjsBody* b, const std::string& name, Vec3 pos, Quat quat) {
  mjsSite* s = mjs_addSite(b, nullptr);
  mjs_setString(s->name, name.c_str());
  for (int i = 0; i < 3; ++i) s->pos[i] = pos[static_cast<std::size_t>(i)];
  for (int i = 0; i < 4; ++i) s->quat[i] = quat[static_cast<std::size_t>(i)];
  s->size[0] = 0.005;
  return s;
}

void RobotBuilder::imu(mjsBody* b, const std::string& name) {
  site(b, name, {0, 0, 0});
  for (const auto& [suffix, type] : {std::pair{"_accel", mjSENS_ACCELEROMETER}, std::pair{"_gyro", mjSENS_GYRO}}) {
    mjsSensor* s = mjs_addSensor(spec_);
    mjs_setString(s->name, (name + suffix).c_str());
    s->type = type;
    s->objtype = mjOBJ_SITE;
    mjs_setString(s->objname, name.c_str());
  }
}

}  // namespace scenario
