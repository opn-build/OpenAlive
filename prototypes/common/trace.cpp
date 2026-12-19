#include "trace.hpp"

#include "raii.hpp"

#include <cstdarg>
#include <algorithm>
#include <cstdio>

namespace oa {

static Handle file;

void open_trace(const std::wstring& path) {
    if (path.empty()) return;
    const HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) file.reset(h);
}

void trace(const char* format, ...) {
    if (!file) return;
    char line[256];
    int n = std::snprintf(line, sizeof line, "%llu %lu ", GetTickCount64(), GetCurrentThreadId());
    va_list args;
    va_start(args, format);
    const int m = std::vsnprintf(line + n, sizeof line - n - 1, format, args);
    va_end(args);
    if (m < 0) return;
    n = std::min<int>(n + m, sizeof line - 2);
    line[n++] = '\n';
    DWORD written;
    WriteFile(file.get(), line, n, &written, nullptr);  // one append per line
}

}  // namespace oa
