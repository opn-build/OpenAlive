// The package of the Microsoft Store (ADR 0029).
#pragma once
#include <string>
#include <string_view>

namespace oa {

// If it is the family name of the package of OpenAlive.
bool is_store_package(std::wstring_view family);
// That name if this process runs from the package; otherwise empty, as with the installer
// and the portable build. A packaged program that starts them may pass them its identity.
std::wstring package_family();
// Full path of a file in the folder where that package keeps its data. Windows creates
// the folder with the package and deletes it when it is uninstalled.
std::wstring package_file(const std::wstring& family, const wchar_t* name);

}  // namespace oa
