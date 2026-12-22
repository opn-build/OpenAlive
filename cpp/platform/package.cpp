#include "platform/package.hpp"

#include "platform/windows.hpp"

#include <appmodel.h>
#include <shlobj_core.h>

#include <system_error>

namespace oa {

std::wstring package_family() {
    wchar_t name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1]{};
    UINT32 size = static_cast<UINT32>(std::size(name));
    return GetCurrentPackageFamilyName(&size, name) == ERROR_SUCCESS ? name : L"";
}

std::wstring package_file(const std::wstring& family, const wchar_t* name) {
    wchar_t* folder = nullptr;
    // The real folder: Windows does not redirect what is inside of Packages.
    const HRESULT found = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_NO_PACKAGE_REDIRECTION, nullptr, &folder);
    const std::unique_ptr<wchar_t, Closer<CoTaskMemFree>> owner(folder);
    if (FAILED(found)) throw std::system_error(found, std::system_category());
    return std::wstring(folder) + L"\\Packages\\" + family + L"\\LocalState\\" + name;
}

}  // namespace oa
