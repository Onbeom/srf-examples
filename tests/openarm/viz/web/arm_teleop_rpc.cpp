#include "viz/web/arm_teleop_rpc.hpp"

#include <stdexcept>
#include <utility>

#include "srf_engine/net/origin_state.hpp"

namespace openarm {

using srf_engine::Json;

void ArmTeleopRpc::add_to(srf_viz::web::WebRpc& rpc) {
  const auto add = [this, &rpc](const std::string& what, auto act) {
    rpc.add("openarm/" + what, [this, act](const Json& params, const srf_viz::web::WebRpc::Notify&) {
      return turn(params, [&act, &params](ArmPage& page) { act(page, params); });
    });
  };
  add("tick", [](ArmPage&, const Json&) {});
  add("start", [](ArmPage& page, const Json&) { page.mover().start(); });
  add("stop", [](ArmPage& page, const Json&) { page.mover().halt(); });
  add("home", [](ArmPage& page, const Json&) { page.mover().home(); });
  add("torque", [](ArmPage& page, const Json& params) {
    if (!params["on"].is_bool()) throw std::invalid_argument("on: true or false");
    page.mover().torque(params["on"].as_bool(), params["joint"].is_string() ? params["joint"].as_string() : std::string());
  });
  add("slide", [](ArmPage& page, const Json& params) {
    if (!params["goals"].is_object()) return;
    for (const auto& [joint, to] : params["goals"].as_object()) if (to.is_number()) page.mover().slide(joint, to.as_double());  // null 은 0 으로 읽힌다
  });
  add("plan", [](ArmPage& page, const Json& params) { page.plan(params); });
  add("execute", [](ArmPage& page, const Json& params) { page.execute(params); });
}

Json ArmTeleopRpc::turn(const Json& params, const std::function<void(ArmPage&)>& act) {
  const auto name = params["page"].as_string();
  if (name.empty()) throw std::invalid_argument("page: the name of this page");
  close_gone();
  auto& page = pages_[name];
  if (!page) page = std::make_shared<ArmPage>(teleop_);
  return page->turn(srf_engine::net::detail::publish_target(), act);
}

void ArmTeleopRpc::close_gone() {
  std::erase_if(pages_, [this](auto& one) {
    if (!one.second->gone()) return false;
    closing_.submit([page = std::move(one.second)] {});
    return true;
  });
}

}  // namespace openarm
