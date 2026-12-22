// The number of the version, for the code and for app.rc (ADR 0023).
#pragma once

#define OA_VERSION_MAJOR 2
#define OA_VERSION_MINOR 0
#define OA_VERSION_PATCH 0
#ifdef _DEBUG
#define OA_VERSION_SUFFIX "-dev"
#else
#define OA_VERSION_SUFFIX ""
#endif
#define OA_STR2(x) #x
#define OA_STR(x) OA_STR2(x)
#define OA_VERSION_STR OA_STR(OA_VERSION_MAJOR) "." OA_STR(OA_VERSION_MINOR) "." OA_STR(OA_VERSION_PATCH) OA_VERSION_SUFFIX
#define OA_VERSION_WSTR L"" OA_VERSION_STR
