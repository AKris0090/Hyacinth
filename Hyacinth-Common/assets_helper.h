#pragma once
#include <filesystem>
#include <string>
#include <windows.h>

// AI assisted
inline const std::filesystem::path& assetRoot() {
    static const std::filesystem::path root = [] {
#ifdef HYACINTH_ASSET_DIR
        return std::filesystem::path(HYACINTH_ASSET_DIR);
#else
        wchar_t buf[MAX_PATH];
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        return std::filesystem::path(buf).parent_path() / "assets";
#endif
        }();
    return root;
}

inline std::string assetPath(const std::filesystem::path& rel) {
    return (assetRoot() / rel).string();
}