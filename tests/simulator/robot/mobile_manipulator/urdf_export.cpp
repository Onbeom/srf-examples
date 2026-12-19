#include "robot/mobile_manipulator/urdf_export.hpp"

#include <cmath>
#include <cstdio>
#include <sstream>

#include "srf_engine/math.hpp"

namespace scenario {

namespace {

std::string num(double v) {
  char text[32];
  std::snprintf(text, sizeof(text), "%.6g", std::fabs(v) < 1e-12 ? 0.0 : v);
  return text;
}

std::string origin(const mjtNum* pos, const mjtNum* quat_wxyz) {
  const auto rpy = srf_engine::math::to_rpy(srf_engine::msgs::Quaternion{quat_wxyz[1], quat_wxyz[2], quat_wxyz[3], quat_wxyz[0]});
  return "<origin xyz=\"" + num(pos[0]) + " " + num(pos[1]) + " " + num(pos[2]) + "\" rpy=\"" + num(rpy.roll) + " " + num(rpy.pitch) + " " +
         num(rpy.yaw) + "\"/>";
}

std::string name_of(const mjModel* m, mjtObj type, int id) {
  const char* n = mj_id2name(m, type, id);
  return n != nullptr ? n : "";
}

}  // namespace

std::string export_urdf(const mjModel* m, const std::string& root_body, const std::string& robot_name) {
  const int root = mj_name2id(m, mjOBJ_BODY, root_body.c_str());
  if (root < 0) return {};
  const auto link_name = [&](int body) { return body == root ? std::string("base_link") : name_of(m, mjOBJ_BODY, body); };
  std::ostringstream out;
  out << "<?xml version=\"1.0\"?>\n"
      << "<!-- 시뮬레이터 몸에서 생성 (tests/simulator/tools/generate_mobile_manipulator_urdf). 그 뒤로는 이 파일이 작업 쪽의 로봇 설명이다:\n"
      << "     진실 (시뮬레이터) 과 따로 고쳐도 된다. 다시 뽑으면 덮어쓴다. -->\n"
      << "<robot name=\"" << robot_name << "\">\n";
  // 뿌리: 바닥 (base_footprint) → base_link (바닥 상자 가운데)
  out << "  <link name=\"base_footprint\"/>\n"
      << "  <joint name=\"base_footprint_joint\" type=\"fixed\">\n    <parent link=\"base_footprint\"/>\n    <child link=\"base_link\"/>\n"
      << "    <origin xyz=\"0 0 " << num(m->body_pos[3 * root + 2]) << "\" rpy=\"0 0 0\"/>\n  </joint>\n";

  for (int b = 0; b < m->nbody; ++b) {
    if (m->body_rootid[b] != root) continue;
    const std::string link = link_name(b);
    out << "  <link name=\"" << link << "\">\n";
    if (m->body_mass[b] > 0.0) {
      out << "    <inertial>\n      " << origin(m->body_ipos + 3 * b, m->body_iquat + 4 * b) << "\n      <mass value=\"" << num(m->body_mass[b])
          << "\"/>\n      <inertia ixx=\"" << num(m->body_inertia[3 * b]) << "\" ixy=\"0\" ixz=\"0\" iyy=\"" << num(m->body_inertia[3 * b + 1])
          << "\" iyz=\"0\" izz=\"" << num(m->body_inertia[3 * b + 2]) << "\"/>\n    </inertial>\n";
    }
    for (int g = 0; g < m->ngeom; ++g) {
      if (m->geom_bodyid[g] != b) continue;
      const std::string gname = name_of(m, mjOBJ_GEOM, g);
      const mjtNum* size = m->geom_size + 3 * g;
      const mjtNum* pos = m->geom_pos + 3 * g;
      const mjtNum* quat = m->geom_quat + 4 * g;
      const float* rgba = m->geom_rgba + 4 * g;
      const bool collides = m->geom_contype[g] != 0 || m->geom_conaffinity[g] != 0;
      // (origin, geometry) 조각들: 캡슐은 원기둥 + 양끝 구
      std::vector<std::pair<std::string, std::string>> pieces;
      switch (m->geom_type[g]) {
        case mjGEOM_BOX:
          pieces.emplace_back(origin(pos, quat), "<box size=\"" + num(2 * size[0]) + " " + num(2 * size[1]) + " " + num(2 * size[2]) + "\"/>");
          break;
        case mjGEOM_CYLINDER: pieces.emplace_back(origin(pos, quat), "<cylinder radius=\"" + num(size[0]) + "\" length=\"" + num(2 * size[1]) + "\"/>"); break;
        case mjGEOM_SPHERE: pieces.emplace_back(origin(pos, quat), "<sphere radius=\"" + num(size[0]) + "\"/>"); break;
        case mjGEOM_CAPSULE: {
          pieces.emplace_back(origin(pos, quat), "<cylinder radius=\"" + num(size[0]) + "\" length=\"" + num(2 * size[1]) + "\"/>");
          const srf_engine::msgs::Quaternion q{quat[1], quat[2], quat[3], quat[0]};
          for (const double sign : {1.0, -1.0}) {
            const auto end = srf_engine::math::rotate(q, srf_engine::msgs::Vector3{0, 0, sign * size[1]});
            const mjtNum p[3] = {pos[0] + end.x, pos[1] + end.y, pos[2] + end.z};
            pieces.emplace_back(origin(p, quat), "<sphere radius=\"" + num(size[0]) + "\"/>");
          }
          break;
        }
        default: break;
      }
      for (const auto& [o, geometry] : pieces) {
        out << "    <visual name=\"" << gname << "\">\n      " << o << "\n      <geometry>" << geometry << "</geometry>\n      <material name=\"" << gname
            << "\"><color rgba=\"" << num(rgba[0]) << " " << num(rgba[1]) << " " << num(rgba[2]) << " 1\"/></material>\n    </visual>\n";
        if (collides) out << "    <collision name=\"" << gname << "\">\n      " << o << "\n      <geometry>" << geometry << "</geometry>\n    </collision>\n";
      }
    }
    out << "  </link>\n";

    // 이 몸의 사이트 → 고정 링크 (카메라는 _link + _optical_frame)
    for (int s = 0; s < m->nsite; ++s) {
      if (m->site_bodyid[s] != b) continue;
      const std::string sname = name_of(m, mjOBJ_SITE, s);
      const bool camera = sname.size() >= 6 && sname.compare(sname.size() - 6, 6, "camera") == 0;
      const std::string slink = camera ? sname + "_link" : sname;
      out << "  <link name=\"" << slink << "\"/>\n  <joint name=\"" << slink << "_joint\" type=\"fixed\">\n    <parent link=\"" << link
          << "\"/>\n    <child link=\"" << slink << "\"/>\n    " << origin(m->site_pos + 3 * s, m->site_quat + 4 * s) << "\n  </joint>\n";
      if (camera) {
        out << "  <link name=\"" << sname << "_optical_frame\"/>\n  <joint name=\"" << sname << "_optical_joint\" type=\"fixed\">\n    <parent link=\"" << slink
            << "\"/>\n    <child link=\"" << sname << "_optical_frame\"/>\n    <origin xyz=\"0 0 0\" rpy=\"-1.5707963 0 -1.5707963\"/>\n  </joint>\n";
      }
    }

    if (b == root) continue;
    // 부모와 잇는 관절
    int joint = -1;
    for (int j = 0; j < m->njnt; ++j) {
      if (m->jnt_bodyid[j] == b) joint = j;
    }
    std::string type = "fixed", jname = link + "_joint";
    if (joint >= 0) {
      jname = name_of(m, mjOBJ_JOINT, joint);
      if (m->jnt_type[joint] == mjJNT_SLIDE) type = "prismatic";
      else type = m->jnt_limited[joint] ? "revolute" : "continuous";
    }
    out << "  <joint name=\"" << jname << "\" type=\"" << type << "\">\n    <parent link=\"" << link_name(m->body_parentid[b]) << "\"/>\n    <child link=\""
        << link << "\"/>\n    " << origin(m->body_pos + 3 * b, m->body_quat + 4 * b) << "\n";
    if (joint >= 0) {
      const mjtNum* axis = m->jnt_axis + 3 * joint;
      out << "    <axis xyz=\"" << num(axis[0]) << " " << num(axis[1]) << " " << num(axis[2]) << "\"/>\n";
      double effort = 0.0;
      for (int a = 0; a < m->nu; ++a) {
        if (m->actuator_trntype[a] == mjTRN_JOINT && m->actuator_trnid[2 * a] == joint) effort = m->actuator_forcerange[2 * a + 1];
      }
      const double velocity = type == "prismatic" ? 0.15 : 3.14;  // UR 관절 최고 속도 ~π rad/s · 그리퍼 0.15 m/s
      if (type == "continuous") {
        out << "    <limit effort=\"" << num(effort) << "\" velocity=\"" << num(velocity) << "\"/>\n";
      } else {
        out << "    <limit lower=\"" << num(m->jnt_range[2 * joint]) << "\" upper=\"" << num(m->jnt_range[2 * joint + 1]) << "\" effort=\"" << num(effort)
            << "\" velocity=\"" << num(velocity) << "\"/>\n";
      }
      // 손가락 b = 손가락 a 를 따라간다
      if (jname.size() > 2 && jname.compare(jname.size() - 2, 2, "_b") == 0 && jname.find("gripper") != std::string::npos) {
        out << "    <mimic joint=\"" << jname.substr(0, jname.size() - 2) << "_a\" multiplier=\"1\" offset=\"0\"/>\n";
      }
    }
    out << "  </joint>\n";
  }
  out << "</robot>\n";
  return out.str();
}

}  // namespace scenario
