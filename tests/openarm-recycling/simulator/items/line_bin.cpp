#include "items/line_bin.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace openarm_recycling {

bool LineBin::takes(const std::string& kind) const { return std::find(kinds.begin(), kinds.end(), kind) != kinds.end(); }

std::vector<LineBin> LineBin::all(const srf_engine::Json& line, const std::vector<std::string>& robots) {
  std::vector<LineBin> out;
  std::set<std::string> taken;
  for (const auto& [name, values] : line["bins"].as_object()) {
    LineBin bin{name, {}, values.contains("arm") ? values["arm"].as_string() : "", {}, line["bin_top"].as_double(), {values["inside"].as_array().at(0).as_double(), values["inside"].as_array().at(1).as_double()}, {}};
    if (!bin.arm.empty() && bin.arm != "left" && bin.arm != "right") throw std::runtime_error("bins: " + name + ": arm must be left or right");
    for (const auto& kind : values["kinds"].as_array()) {
      if (!taken.insert(kind.as_string()).second) throw std::runtime_error("bins: two bins take " + kind.as_string());
      bin.kinds.push_back(kind.as_string());
    }
    if (values.contains("limp")) for (const auto& kind : values["limp"].as_array()) {
      if (!bin.takes(kind.as_string())) throw std::runtime_error("bins: " + name + ": limp: does not take " + kind.as_string());
      bin.limp.push_back(kind.as_string());
    }
    if (bin.arm.empty()) {
      out.push_back(std::move(bin));
      continue;
    }
    for (std::size_t i = 0; i < robots.size(); ++i) {
      out.push_back(bin);
      out.back().name += "_" + std::to_string(i + 1), out.back().robot = robots[i];
    }
  }
  return out;
}

}  // namespace openarm_recycling
