// The notice of new versions (ADR 0025): when to ask GitHub, and what the answer means.
// The request itself is in platform/update_check.
#pragma once
#include "core/config.hpp"
#include "core/schedule.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace oa {

struct Release {
    std::string tag;  // "v2.0.1"
    std::string url;  // its page

    bool operator==(const Release&) const = default;
};

// By numbers. A version with anything else, as "-dev" or "-beta", is never newer nor
// has a newer one.
bool is_newer(std::string_view current, std::string_view tag);

// The answer of GitHub. Empty if it is not a final release of this repository.
std::optional<Release> parse_release(std::string_view json);

// Decides, but does nothing itself. Times are in seconds since 1970.
class UpdateNotice {
public:
    UpdateNotice(std::string version, std::int64_t started);

    struct Step {
        bool check = false;                 // ask now; finish() must follow
        std::optional<std::string> notify;  // tell about this version now
        std::optional<std::int64_t> again;  // seconds until something may be due
    };
    // To call at the start, when `again` passes and when the status or the option
    // changes. While the status is active it asks for nothing.
    Step next(const Settings& settings, Status status, std::int64_t now);
    // The body of the answer, or nothing if the request failed.
    void finish(Settings& settings, const std::optional<std::string>& body, std::int64_t now);
    // The user has just turned the option on: no need to wait after the start.
    void turned_on() { not_before_ = 0; }
    // The version that an earlier run told about, if it is still newer.
    void recall(const Settings& settings);

    const std::optional<Release>& available() const { return available_; }

private:
    std::string version_;
    std::int64_t not_before_;  // after the start or a failure
    bool asking_ = false;
    std::optional<Release> available_;
};

}  // namespace oa
