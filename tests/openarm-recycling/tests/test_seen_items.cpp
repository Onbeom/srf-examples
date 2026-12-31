// 앞 로봇에게 들은 물건: 흘러간 자리에서 믿고, 집으려 했던 것은 안 믿고, 제 눈으로 보면 그것이 이긴다
#include <cstdio>
#include <cstdlib>

#include "camera/seen_items.hpp"

using namespace openarm_recycling;

namespace {
void check(bool ok, const char* what) {
  if (!ok) std::fprintf(stderr, "failed: %s\n", what), std::exit(1);
}

BeltItem at(const char* name, double x, double time) {
  BeltItem item;
  item.name = name, item.kind = "metal", item.center.translation = {x, 0.0, 0.9}, item.time = time;
  return item;
}
}  // namespace

int main() {
  const std::map<std::string, double> sure{{"metal", 0.7}, {"paper", 0.55}, {"plastic", 0.55}, {"other", 0.55}};
  SeenItems first("one", 0.0, sure, nullptr);
  SeenItems second("two", 2.0, sure, &first);
  for (const double t : {0.0, 5.0}) first.add(at("a", 0.1 * t, t), "metal", 0.9), first.add(at("b", 0.1 * t - 0.3, t), "plastic", 0.9);
  first.add(at("glimpse", 0.0, 5.0), "metal", 0.9);  // 빠르기를 모른다
  check(first.items({at("a", 0.5, 5.0), at("never", 0.0, 5.0)}, 5.0).size() == 1, "only what the camera saw");

  auto told = second.items({}, 10.0);
  check(told.size() == 2 && told[0].name == "one/a" && std::abs(told[0].center.translation.x - 1.0) < 1e-9 && told[1].kind == "plastic", "told items move on with the belt");
  first.tried("b");
  check(second.items({}, 10.0).size() == 1, "an item the hand went for is not told any more");
  check(second.items({}, 18.0).empty(), "where the own camera looks only its own word counts");

  second.add(at("a", 1.75, 17.0), "other", 0.9);
  told = second.items({at("a", 1.75, 17.0)}, 17.0);
  check(told.size() == 1 && told[0].name == "one/a" && told[0].kind == "other", "the own camera wins, the name stays");
  for (int k = 0; k < 5; ++k) second.in_picture(at("a", 1.75, 17.0)), second.in_picture(at("missed", 1.6, 17.0));
  second.in_picture(at("corner", 1.6, 17.0));
  check(second.report() == "items metal as other 1, never named 1, sure of 1 of 3, before the robot (medians): in the picture 0.40 m, named 0.25 m, sure 0.25 m, told by the robot before and met 1, another item taken for it 0", second.report().c_str());

  SeenItems unsure("three", 0.0, sure, nullptr);
  for (const double t : {0.0, 5.0}) unsure.add(at("c", 0.1 * t, t), "paper", 0.5);
  check(unsure.items({at("c", 0.5, 5.0)}, 5.0).empty() && unsure.passed_on(5.0).empty(), "seen but not sure: nobody goes for it");
  unsure.add(at("c", 0.5, 5.0), "metal", 0.9);
  check(unsure.items({at("c", 0.5, 5.0)}, 5.0).empty(), "sure once of another kind than the one said most does not count");
  unsure.add(at("c", 0.5, 5.0), "paper", 0.6);
  check(unsure.items({at("c", 0.5, 5.0)}, 5.0).size() == 1, "sure once is enough");
  unsure.add(at("cup", 0.0, 5.0), "metal", 0.65);
  check(unsure.items({at("cup", 0.0, 5.0)}, 5.0).empty(), "each kind has its own score");
  unsure.add(at("cup", 0.0, 5.0), "metal", 0.75);
  check(unsure.items({at("cup", 0.0, 5.0)}, 5.0).size() == 1, "metal is sure at its own score");
  unsure.add(at("bulb", 0.0, 5.0), "bulb", 0.99);
  check(unsure.items({at("bulb", 0.0, 5.0)}, 5.0).empty(), "a kind without a score is never picked");
  std::puts("ok");
}
