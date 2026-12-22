#include "platform/config_file.hpp"

#include "platform/windows.hpp"

namespace oa {
namespace {

struct FileCloser {
    using pointer = HANDLE;
    void operator()(HANDLE file) const noexcept {
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    }
};
using File = std::unique_ptr<void, FileCloser>;

Result write_file(const std::wstring& path, std::string_view text) {
    const File file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.get() == INVALID_HANDLE_VALUE) return last_error();
    DWORD written = 0;
    if (!WriteFile(file.get(), text.data(), static_cast<DWORD>(text.size()), &written, nullptr)) return last_error();
    // Otherwise the new name could reach the disk before the content.
    if (!FlushFileBuffers(file.get())) return last_error();
    return {};
}

}  // namespace

std::wstring executable_path() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (size < path.size()) {
            path.resize(size);
            return path;
        }
        path.resize(path.size() * 2);
    }
}

std::wstring path_beside_program(const wchar_t* name) {
    std::wstring path = executable_path();
    path.resize(path.rfind(L'\\') + 1);
    return path + name;
}

ConfigFile::ConfigFile() : path_(path_beside_program(L"config.json")) {}

std::expected<std::optional<std::string>, ErrorCode> ConfigFile::read() {
    const File file(CreateFileW(path_.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.get() == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return std::nullopt;
        return std::unexpected<ErrorCode>(error);
    }
    std::string text;
    char block[4096];
    for (DWORD size = 0;;) {
        if (!ReadFile(file.get(), block, sizeof block, &size, nullptr)) return last_error();
        if (size == 0) return text;
        text.append(block, size);
    }
}

Result ConfigFile::write(std::string_view text) {
    const std::wstring temporary = path_ + L".tmp";
    Result result = write_file(temporary, text);
    if (result && !MoveFileExW(temporary.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        result = last_error();
    if (!result) DeleteFileW(temporary.c_str());
    return result;
}

Result ConfigFile::keep_copy() {
    if (!CopyFileW(path_.c_str(), (path_ + L".damaged").c_str(), FALSE)) return last_error();
    return {};
}

Result ConfigFile::remove() {
    if (!DeleteFileW(path_.c_str())) return last_error();
    return {};
}

}  // namespace oa
