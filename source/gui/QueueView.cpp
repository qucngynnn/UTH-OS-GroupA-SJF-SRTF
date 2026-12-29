#include "QueueView.h"

#include <algorithm>
#include <cstdio>

namespace os_sch::gui {

namespace {
constexpr const wchar_t* kQueueClassName = L"OS_SCH_QueueView";

COLORREF eventBadgeColor(TraceEventType type) {
    switch (type) {
        case TraceEventType::ARRIVAL:  return RGB(14, 165, 233);
        case TraceEventType::DISPATCH: return RGB(16, 185, 129);
        case TraceEventType::PREEMPT:  return RGB(220, 38, 38);
        case TraceEventType::COMPLETE: return RGB(99, 102, 241);
        case TraceEventType::IDLE:     return RGB(100, 116, 139);
    }
    return RGB(100, 116, 139);
}
} // namespace

QueueView::~QueueView() {
    if (font_title_) DeleteObject(font_title_);
    if (font_bold_) DeleteObject(font_bold_);
    if (font_text_) DeleteObject(font_text_);
}

bool QueueView::create(HWND parent, int id, int x, int y, int width, int height) {
    static bool registered = false;
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = QueueView::wndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = kQueueClassName;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        registered = true;
    }

    font_title_ = createUiFont(-15, FW_BOLD);
    font_bold_ = createUiFont(-13, FW_SEMIBOLD);
    font_text_ = createUiFont(-13, FW_NORMAL);

    hwnd_ = CreateWindowExW(
        0,
        kQueueClassName,
        L"",
        WS_CHILD | WS_VISIBLE,
        x, y, width, height,
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        hInst,
        this);
    return hwnd_ != nullptr;
}

void QueueView::setBounds(int x, int y, int width, int height) {
    if (hwnd_) {
        MoveWindow(hwnd_, x, y, width, height, TRUE);
    }
}

void QueueView::setStep(const TraceEvent* event,
                        AlgorithmType algo,
                        std::size_t step_index,
                        std::size_t total_steps) {
    algo_ = algo;
    step_index_ = step_index;
    total_steps_ = total_steps;
    if (event) {
        current_event_ = *event;
        has_event_ = true;
    } else {
        has_event_ = false;
    }
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void QueueView::clear() {
    has_event_ = false;
    step_index_ = 0;
    total_steps_ = 0;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

LRESULT CALLBACK QueueView::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }

    auto* self = reinterpret_cast<QueueView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self && msg == WM_PAINT) {
        self->onPaint();
        return 0;
    }
    if (msg == WM_ERASEBKGND) {
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void QueueView::onPaint() {
    PAINTSTRUCT ps{};
    HDC hdc_win = BeginPaint(hwnd_, &ps);

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int w = std::max(1L, rc.right - rc.left);
    const int h = std::max(1L, rc.bottom - rc.top);

    HDC hdc = CreateCompatibleDC(hdc_win);
    HBITMAP bmp = CreateCompatibleBitmap(hdc_win, w, h);
    HBITMAP old_bmp = reinterpret_cast<HBITMAP>(SelectObject(hdc, bmp));

    // Nen ngoai + Card trang bo tron
    HBRUSH outer_br = CreateSolidBrush(RGB(241, 245, 249));
    FillRect(hdc, &rc, outer_br);
    DeleteObject(outer_br);

    RECT card_rc{0, 0, w, h};
    fillRoundRect(hdc, card_rc, 10, RGB(255, 255, 255), RGB(203, 213, 225));

    RECT accent_rc{14, 12, 18, 30};
    fillRoundRectSolid(hdc, accent_rc, 2, RGB(16, 185, 129));

    SetBkMode(hdc, TRANSPARENT);
    HFONT old_font = reinterpret_cast<HFONT>(SelectObject(hdc, font_title_));
    SetTextColor(hdc, RGB(15, 23, 42));

    std::wstring title = L"Tr\u1EA1ng th\u00E1i CPU & Ready Queue (";
    title += (algo_ == AlgorithmType::SRTF) ? L"SRTF)" : L"SJF)";
    RECT title_rc{26, 9, w - 14, 33};
    DrawTextW(hdc, title.c_str(), -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    if (!has_event_) {
        SelectObject(hdc, font_text_);
        SetTextColor(hdc, RGB(100, 116, 139));
        RECT empty_rc{14, 44, w - 14, h - 14};
        DrawTextW(hdc, L"Ch\u01B0a c\u00F3 d\u1EEF li\u1EC7u trace.\nNh\u1EA5n \"Ch\u1EA1y m\u00F4 ph\u1ECFng\" \u0111\u1EC3 b\u1EAFt \u0111\u1EA7u.",
                  -1, &empty_rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK | DT_NOPREFIX);
    } else {
        // Hang thong tin buoc + badge su kien
        SelectObject(hdc, font_bold_);
        wchar_t step_buf[128];
        std::swprintf(step_buf, 128, L"B\u01B0\u1EDBc %zu / %zu   |   t = %lld   |   CS: %lld",
                      step_index_ + 1, total_steps_, current_event_.time, current_event_.context_switches);
        SetTextColor(hdc, RGB(51, 65, 85));
        RECT step_rc{14, 38, w - 118, 62};
        DrawTextW(hdc, step_buf, -1, &step_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        RECT badge_rc{std::max(14, w - 110), 39, w - 14, 61};
        fillRoundRectSolid(hdc, badge_rc, 8, eventBadgeColor(current_event_.event_type));
        SetTextColor(hdc, RGB(255, 255, 255));
        std::wstring ev_w = utf8ToWide(toString(current_event_.event_type));
        DrawTextW(hdc, ev_w.c_str(), -1, &badge_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        // Khung CPU dang chay
        RECT cpu_lbl{14, 70, w - 14, 90};
        SetTextColor(hdc, RGB(71, 85, 105));
        SelectObject(hdc, font_text_);
        DrawTextW(hdc, L"CPU \u0111ang th\u1EF1c thi:", -1, &cpu_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        RECT cpu_box{14, 93, w - 14, 137};
        const bool is_idle = (current_event_.running_pid == "IDLE");
        if (is_idle) {
            fillRoundRect(hdc, cpu_box, 8, RGB(241, 245, 249), RGB(203, 213, 225));
        } else {
            fillRoundRectSolid(hdc, cpu_box, 8, colorForPid(current_event_.running_pid));
        }

        SelectObject(hdc, font_bold_);
        SetTextColor(hdc, is_idle ? RGB(71, 85, 105) : RGB(255, 255, 255));
        wchar_t cpu_txt[128];
        if (is_idle) {
            std::swprintf(cpu_txt, 128, L"IDLE (CPU r\u1EA3nh)");
        } else {
            std::wstring pid_w = utf8ToWide(current_event_.running_pid);
            std::swprintf(cpu_txt, 128, L"%ls   \u2022   Remaining: %lld", pid_w.c_str(), current_event_.remaining_time);
        }
        DrawTextW(hdc, cpu_txt, -1, &cpu_box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        // Khung Ready Queue
        RECT rq_lbl{14, 146, w - 14, 166};
        SelectObject(hdc, font_text_);
        SetTextColor(hdc, RGB(71, 85, 105));
        DrawTextW(hdc, L"Ready Queue (th\u1EE9 t\u1EF1 \u01B0u ti\u00EAn Min-Heap):", -1, &rq_lbl,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        RECT rq_area{14, 170, w - 14, h - 14};
        fillRoundRect(hdc, rq_area, 8, RGB(248, 250, 252), RGB(226, 232, 240));

        if (current_event_.ready_queue.empty()) {
            SetTextColor(hdc, RGB(148, 163, 184));
            DrawTextW(hdc, L"(H\u00E0ng \u0111\u1EE3i r\u1ED7ng)", -1, &rq_area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else {
            int cx = rq_area.left + 10;
            int cy = rq_area.top + 10;
            const int chip_w = 64;
            const int chip_h = 28;
            const int arrow_w = 18;
            SelectObject(hdc, font_bold_);

            for (std::size_t i = 0; i < current_event_.ready_queue.size(); ++i) {
                if (cx + chip_w > rq_area.right - 10) {
                    cx = rq_area.left + 10;
                    cy += chip_h + 8;
                    if (cy + chip_h > rq_area.bottom - 6) {
                        RECT more_rc{cx, cy, rq_area.right - 10, rq_area.bottom - 6};
                        SetTextColor(hdc, RGB(71, 85, 105));
                        DrawTextW(hdc, L"...", -1, &more_rc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                        break;
                    }
                }

                RECT chip{cx, cy, cx + chip_w, cy + chip_h};
                const std::string& pid = current_event_.ready_queue[i];
                fillRoundRectSolid(hdc, chip, 6, colorForPid(pid));

                SetTextColor(hdc, RGB(255, 255, 255));
                std::wstring pid_w = utf8ToWide(pid);
                DrawTextW(hdc, pid_w.c_str(), -1, &chip, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                cx += chip_w;

                if (i + 1 < current_event_.ready_queue.size() && cx + arrow_w + chip_w <= rq_area.right - 10) {
                    RECT arr_rc{cx, cy, cx + arrow_w, cy + chip_h};
                    SetTextColor(hdc, RGB(148, 163, 184));
                    DrawTextW(hdc, L"\u2192", -1, &arr_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    cx += arrow_w;
                } else {
                    cx += 8;
                }
            }
        }
    }

    SelectObject(hdc, old_font);
    BitBlt(hdc_win, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(hdc);
    EndPaint(hwnd_, &ps);
}

} // namespace os_sch::gui
