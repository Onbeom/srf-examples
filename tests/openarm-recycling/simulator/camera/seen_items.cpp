#include "camera/seen_items.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace openarm_recycling {

std::string SeenItems::Seen::kind() const {
  return std::max_element(votes.begin(), votes.end(), [](const auto& a, const auto& b) { return a.second.sum < b.second.sum; })->first;
}

bool SeenItems::sure(const Seen& seen) const {
  const auto kind = seen.kind();
  const auto least = sure_.find(kind);
  return least != sure_.end() && seen.votes.at(kind).best >= least->second;
}

bool SeenItems::named(const std::string& name) const {
  return std::any_of(seen_.begin(), seen_.end(), [&](const auto& one) { return one.second.name == name; });
}

void SeenItems::add(const BeltItem& item, const std::string& said, double score) {
  const std::lock_guard lock(mutex_);
  auto& seen = seen_[item.name];
  if (seen.name.empty()) {
    std::string name = item.name;
    double nearest = kSame;
    if (before_ != nullptr) for (const auto& told : before_->passed_on(item.time)) {
      const double off = std::hypot(told.center.translation.x - item.center.translation.x, told.center.translation.y - item.center.translation.y);
      if (off < nearest && !named(told.name)) nearest = off, name = told.name;
    }
    if (name != item.name) ++matched_, mixed_up_ += !name.ends_with("/" + item.name);
    seen.name = name, seen.truth = item.kind, seen.first = item;
  }
  seen.last = item;
  auto& vote = seen.votes[said];
  vote.sum += score, vote.best = std::max(vote.best, score);
  if (!seen.sure && sure(seen)) seen.sure = item.center.translation.x;
}

void SeenItems::in_picture(const BeltItem& item) {
  const std::lock_guard lock(mutex_);
  auto& seen = pictures_[item.name];
  if (seen.times++ == 0) seen.x = item.center.translation.x;
}

void SeenItems::tried(const std::string& name) {
  const std::lock_guard lock(mutex_);
  for (auto& [truth, seen] : seen_) if (seen.name == name) seen.tried = true;
}

std::vector<BeltItem> SeenItems::items(std::vector<BeltItem> known, double now) const {
  std::vector<BeltItem> out;
  const std::lock_guard lock(mutex_);
  for (auto& item : known) {
    const auto seen = seen_.find(item.name);
    if (seen == seen_.end() || !sure(seen->second)) continue;
    item.kind = seen->second.kind(), item.name = seen->second.name;
    out.push_back(std::move(item));
  }
  if (before_ != nullptr) for (auto& told : before_->passed_on(now)) if (told.center.translation.x < x_ - kInView && !named(told.name)) out.push_back(std::move(told));
  return out;
}

std::vector<BeltItem> SeenItems::passed_on(double now) const {
  std::vector<BeltItem> out;
  const std::lock_guard lock(mutex_);
  for (const auto& [truth, seen] : seen_) {
    const double watched = seen.last.time - seen.first.time;
    if (seen.tried || watched < kWatched || !sure(seen)) continue;
    auto item = seen.last;
    item.velocity = {(item.center.translation.x - seen.first.center.translation.x) / watched, 0.0, 0.0};  // 옆으로 구르던 것은 난간에서 멎는다
    item.center.translation.x += item.velocity.x * (now - item.time), item.time = now;
    item.kind = seen.kind(), item.name = robot_ + "/" + seen.name;
    out.push_back(std::move(item));
  }
  return out;
}

std::string SeenItems::report() const {
  const std::lock_guard lock(mutex_);
  std::map<std::string, int> said;
  std::vector<double> pictured, named, sure;  // m: 그때 로봇의 가운데까지
  for (const auto& [name, seen] : pictures_) pictured.push_back(x_ - seen.x);
  for (const auto& [name, seen] : seen_) {
    ++said[seen.truth + " as " + seen.kind()], named.push_back(x_ - seen.first.center.translation.x);
    if (seen.sure) sure.push_back(x_ - *seen.sure);
  }
  const auto middle = [](std::vector<double>& all) {
    if (all.empty()) return 0.0;
    std::nth_element(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(all.size() / 2), all.end());
    return all[all.size() / 2];
  };
  const auto never = std::count_if(pictures_.begin(), pictures_.end(), [&](const auto& one) { return one.second.times >= 5 && !seen_.contains(one.first); });
  std::string out = "items";
  for (const auto& [text, count] : said) out += " " + text + " " + std::to_string(count) + ",";
  out += " never named " + std::to_string(never) + ",";
  char text[160];
  std::snprintf(text, sizeof(text), " sure of %zu of %zu, before the robot (medians): in the picture %.2f m, named %.2f m, sure %.2f m,", sure.size(), pictures_.size(), middle(pictured), middle(named), middle(sure));
  out += text;
  if (before_ != nullptr) out += " told by the robot before and met " + std::to_string(matched_) + ", another item taken for it " + std::to_string(mixed_up_) + ",";
  out.pop_back();
  return out;
}

}  // namespace openarm_recycling