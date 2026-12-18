#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <string>
#include <vector>

namespace os_sch::gui {

inline std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return L"";
    }
    const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) {
        return std::wstring(utf8.begin(), utf8.end());
    }
    std::wstring wide(static_cast<std::size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &wide[0], len);
    return wide;
}

inline std::string wideToUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return "";
    }
    const int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
                                        nullptr, 0, nullptr, nullptr);
    if (len <= 0) {
        return std::string(wide.begin(), wide.end());
    }
    std::string utf8(static_cast<std::size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
                        &utf8[0], len, nullptr, nullptr);
    return utf8;
}

inline COLORREF colorForPid(const std::string& pid) {
    static const COLORREF kPalette[] = {
        RGB(59, 130, 246),  // Blue
        RGB(16, 185, 129),  // Emerald
        RGB(245, 158, 11),  // Amber
        RGB(139, 92, 246),  // Violet
        RGB(236, 72, 153),  // Pink
        RGB(20, 184, 166),  // Teal
        RGB(249, 115, 22),  // Orange
        RGB(99, 102, 241),  // Indigo
        RGB(14, 165, 233),  // Sky
        RGB(132, 204, 22),  // Lime
    };
    unsigned int h = 2166136261u;
    for (unsigned char c : pid) {
        h ^= c;
        h *= 16777619u;
    }
    return kPalette[h % (sizeof(kPalette) / sizeof(kPalette[0]))];
}

inline HFONT createUiFont(int height_px, int weight = FW_NORMAL) {
    return CreateFontW(
        height_px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

} // namespace os_sch::gui
