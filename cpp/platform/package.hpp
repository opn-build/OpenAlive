// The package of the Microsoft Store (ADR 0029).
#pragma once
#include <string>

namespace oa {

// The family name of the package this process runs from; empty outside of one, as with
// the installer and the portable build.
std::wstring package_family();
// Full path of a file in the folder where that package keeps its data. Windows creates
// the folder with the package and deletes it when it is uninstalled.
std::wstring package_file(const std::wstring& family, const wchar_t* name);

}  // namespace oa
