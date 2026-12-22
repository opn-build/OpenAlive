#include "core/update.hpp"

#include "core/json.hpp"

#include <algorithm>
#include <charconv>
#include <vector>

namespace oa {
namespace {

constexpr std::string_view kReleases = "https://github.com/opn-build/OpenAlive/releases/";
constexpr std::int64_t kAfterStart = 60;
constexpr std::int64_t kAfterFailure = 60 * 60;
constexpr std::int64_t kAfterAnswer = 24 * 60 * 60;

std::optional<std::vector<unsigned>> numbers(std::string_view version) {
    if (version.starts_with('v')) version.remove_prefix(1);
    std::vector<unsigned> out;
    for (;;) {
        unsigned number = 0;
        const auto [end, error] = std::from_chars(version.data(), version.data() + version.size(), number);
        if (error != std::errc{}) return {};
        out.push_back(number);
        version.remove_prefix(static_cast<std::size_t>(end - version.data()));
        if (version.empty()) return out;
        if (version.front() != '.') return {};
        version.remove_prefix(1);
    }
}

}  // namespace

bool is_newer(std::string_view current, std::string_view tag) {
    auto a = numbers(current);
    auto b = numbers(tag);
    if (!a || !b) return false;
    const std::size_t size = std::max(a->size(), b->size());
    a->resize(size);
    b->resize(size);
    return *b > *a;
}

std::optional<Release> parse_release(std::string_view json) {
    const auto members = json::parse_object(json);
    if (!members) return {};
    Release release;
    for (const auto& [key, value] : *members) {
        if (key == "tag_name") release.tag = value.as_string().value_or("");
        if (key == "html_url") release.url = value.as_string().value_or("");
        if ((key == "draft" || key == "prerelease") && value.as_bool().value_or(true)) return {};
    }
    if (!numbers(release.tag) || !release.url.starts_with(kReleases)) return {};
    return release;
}

UpdateNotice::UpdateNotice(std::string version, std::int64_t started)
    : version_(std::move(version)), not_before_(started + kAfterStart) {}

UpdateNotice::Step UpdateNotice::next(const Settings& settings, Status status, std::int64_t now) {
    Step step;
    if (!settings.update_check || status == Status::active) return step;
    if (available_ && available_->tag != settings.update_notified) step.notify = available_->tag;
    if (asking_) return step;
    std::int64_t due = now;
    // A time that is too far ahead means that the clock went back.
    if (not_before_ <= now + kAfterFailure) due = std::max(due, not_before_);
    if (settings.update_checked <= now) due = std::max(due, settings.update_checked + kAfterAnswer);
    if (due > now) {
        step.again = due - now;
    } else {
        step.check = asking_ = true;
    }
    return step;
}

void UpdateNotice::finish(Settings& settings, const std::optional<std::string>& body, std::int64_t now) {
    asking_ = false;
    if (!settings.update_check) return;
    auto release = body ? parse_release(*body) : std::nullopt;
    if (!release) {
        not_before_ = now + kAfterFailure;
        return;
    }
    settings.update_checked = now;
    available_.reset();
    if (is_newer(version_, release->tag)) available_ = std::move(release);
}

void UpdateNotice::recall(const Settings& settings) {
    const std::string& tag = settings.update_notified;
    if (is_newer(version_, tag)) available_ = Release{tag, std::string(kReleases) + "tag/" + tag};
}

}  // namespace oa
