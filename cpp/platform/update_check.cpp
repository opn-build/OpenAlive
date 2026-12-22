#include "platform/update_check.hpp"

#include "core/version.h"

#include <winhttp.h>

#include <mutex>
#include <system_error>
#include <thread>

namespace oa {
namespace {

using Internet = std::unique_ptr<void, Closer<WinHttpCloseHandle>>;

constexpr std::size_t kMaxBody = 256 * 1024;
constexpr int kTimeout = 10'000;  // of each part of the request

}  // namespace

std::optional<std::string> fetch_latest_release() {
    // Loaded late, and never from the folder of the program.
    if (!LoadLibraryExW(L"winhttp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) return {};
    const Internet session(WinHttpOpen(L"OpenAlive/" OA_VERSION_WSTR, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                       WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session || !WinHttpSetTimeouts(session.get(), kTimeout, kTimeout, kTimeout, kTimeout)) return {};
    const Internet server(WinHttpConnect(session.get(), L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!server) return {};
    const Internet request(WinHttpOpenRequest(server.get(), L"GET", L"/repos/opn-build/OpenAlive/releases/latest", nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!request) return {};
    if (!WinHttpSendRequest(request.get(), L"Accept: application/vnd.github+json", static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0,
                            0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr))
        return {};
    DWORD status = 0;
    DWORD size = sizeof status;
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status,
                             &size, WINHTTP_NO_HEADER_INDEX) ||
        status != HTTP_STATUS_OK)
        return {};
    std::string body;
    char block[4096];
    for (DWORD read = 0;;) {
        if (!WinHttpReadData(request.get(), block, sizeof block, &read)) return {};
        if (read == 0) return body;
        body.append(block, read);
        if (body.size() > kMaxBody) return {};
    }
}

struct UpdateCheck::Shared {
    std::mutex mutex;
    std::optional<std::string> body;  // guarded by mutex
};

UpdateCheck::UpdateCheck(Fetch fetch, HWND window, UINT message)
    : fetch_(std::move(fetch)), window_(window), message_(message), shared_(std::make_shared<Shared>()) {}

bool UpdateCheck::start() {
    try {
        std::thread([fetch = fetch_, window = window_, message = message_, shared = shared_] {
            std::optional<std::string> body;
            try {
                body = fetch();
            } catch (...) {  // as any other failure
            }
            {
                const std::lock_guard lock(shared->mutex);
                shared->body = std::move(body);
            }
            PostMessageW(window, message, 0, 0);
        }).detach();
        return true;
    } catch (const std::system_error&) {
        return false;
    }
}

std::optional<std::string> UpdateCheck::take() {
    const std::lock_guard lock(shared_->mutex);
    return std::exchange(shared_->body, std::nullopt);
}

}  // namespace oa
