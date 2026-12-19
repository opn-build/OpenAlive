#include "options.hpp"

#include <windows.h>
#include <shellapi.h>

#include <cwchar>
#include <memory>
#include <string_view>

namespace oa {

std::optional<Options> parse_options() {
    int count = 0;
    const std::unique_ptr<LPWSTR, decltype(&LocalFree)> args(
        CommandLineToArgvW(GetCommandLineW(), &count), LocalFree);
    if (!args) return std::nullopt;

    Options o;
    for (int i = 1; i < count; ++i) {
        const std::wstring_view arg = args.get()[i];
        const wchar_t* value = i + 1 < count ? args.get()[i + 1] : nullptr;
        if (arg == L"--active") o.active = true;
        else if (arg == L"--close-exits") o.close_exits = true;
        else if (arg == L"--ignore-idle") o.ignore_idle = true;
        else if (arg == L"--high-contrast") o.high_contrast = true;
        else if (arg == L"--no-undocumented") o.no_undocumented = true;
        else if (arg == L"--software") o.software_rendering = true;
        else if (arg == L"--test-hooks") o.test_hooks = true;
        else if (!value) return std::nullopt;
        else if (arg == L"--theme") {
            const std::wstring_view v = value;
            if (v == L"light") o.theme = ThemeChoice::light;
            else if (v == L"dark") o.theme = ThemeChoice::dark;
            else return std::nullopt;
            ++i;
        } else if (arg == L"--interval") {
            o.interval_seconds = static_cast<int>(std::wcstol(value, nullptr, 10));
            if (o.interval_seconds < 5 || o.interval_seconds > 3600) return std::nullopt;
            ++i;
        } else if (arg == L"--work") {
            unsigned h1, m1, h2, m2;
            if (swscanf_s(value, L"%2u:%2u-%2u:%2u", &h1, &m1, &h2, &m2) != 4) return std::nullopt;
            const WorkHours w{(h1 * 60LL + m1) * 60'000, (h2 * 60LL + m2) * 60'000};
            if (w.start >= w.end || w.end >= kDay) return std::nullopt;
            o.work = w;
            ++i;
        } else if (arg == L"--trace") {
            o.trace_path = value;
            ++i;
        } else return std::nullopt;
    }
    return o;
}

}  // namespace oa
