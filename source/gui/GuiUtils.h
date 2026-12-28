#pragma once

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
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
        RGB(37, 99, 235),   // Blue 600
        RGB(16, 185, 129),  // Emerald 500
        RGB(139, 92, 246),  // Violet 500
        RGB(245, 158, 11),  // Amber 500
        RGB(236, 72, 153),  // Pink 500
        RGB(13, 148, 136),  // Teal 600
        RGB(234, 88, 12),   // Orange 600
        RGB(79, 70, 229),   // Indigo 600
        RGB(2, 132, 199),   // Sky 600
        RGB(101, 163, 13),  // Lime 600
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

inline void fillRoundRect(HDC hdc, const RECT& rc, int radius, COLORREF fill_color, COLORREF border_color) {
    HBRUSH br = CreateSolidBrush(fill_color);
    HPEN pen = CreatePen(PS_SOLID, 1, border_color);
    HBRUSH old_br = reinterpret_cast<HBRUSH>(SelectObject(hdc, br));
    HPEN old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, pen));
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(br);
    DeleteObject(pen);
}

inline void fillRoundRectSolid(HDC hdc, const RECT& rc, int radius, COLORREF fill_color) {
    fillRoundRect(hdc, rc, radius, fill_color, fill_color);
}

} // namespace os_sch::gui
