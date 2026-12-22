// Asks GitHub for the latest release and tells what each version would find.
//   real_update_check [version...]
#include "core/update.hpp"
#include "platform/update_check.hpp"

#include <cstdio>

int main(int argc, char** argv) {
    const auto body = oa::fetch_latest_release();
    if (!body) return std::puts("The request failed"), 1;
    const auto release = oa::parse_release(*body);
    if (!release) return std::puts("Not a release"), 1;
    std::printf("Latest: %s, %s\n", release->tag.c_str(), release->url.c_str());
    for (int i = 1; i < argc; ++i) std::printf("%s: %s\n", argv[i], oa::is_newer(argv[i], release->tag) ? "notice" : "no notice");
    return 0;
}
