#pragma once
#include <string>

namespace oa {

// Test aid: appends "<tick ms> <thread id> <text>" to the file given by --trace.
void open_trace(const std::wstring& path);
void trace(const char* format, ...);

}  // namespace oa
