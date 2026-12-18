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

    font_title_ = createUiFont(-15, FW_SEMIBOLD);
    font_bold_ = createUiFont(-13, FW_BOLD);
    font_text_ = createUiFont(-13, FW_NORMAL);

    hwnd_ = CreateWindowExW(
        0,
        kQueueClassName,
        L"",
        WS_CHILD | WS_VISIBLE | WS_BORDER,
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

    HBRUSH bg_brush = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(hdc, &rc, bg_brush);
    DeleteObject(bg_brush);

    SetBkMode(hdc, TRANSPARENT);
    HFONT old_font = reinterpret_cast<HFONT>(SelectObject(hdc, font_title_));
    SetTextColor(hdc, RGB(15, 23, 42));

    std::wstring title = L"Tr\u1EA1ng th\u00E1i CPU & Ready Queue (";
    title += (algo_ == AlgorithmType::SRTF) ? L"SRTF)" : L"SJF)";
    RECT title_rc{12, 8, w - 12, 32};
    DrawTextW(hdc, title.c_str(), -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (!has_event_) {
        SelectObject(hdc, font_text_);
        SetTextColor(hdc, RGB(100, 116, 139));
        RECT empty_rc{12, 42, w - 12, h - 12};
        DrawTextW(hdc, L"Ch\u01B0a c\u00F3 d\u1EEF li\u1EC7u trace.\nNh\u1EA5n \"Ch\u1EA1y m\u00F4 ph\u1ECFng\" \u0111\u1EC3 b\u1EAFt \u0111\u1EA7u.",
                  -1, &empty_rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
    } else {
        // Dong thong tin buoc + badge su kien
        SelectObject(hdc, font_bold_);
        wchar_t step_buf[128];
        std::swprintf(step_buf, 128, L"B\u01B0\u1EDBc %zu / %zu   |   t = %lld   |   CS: %lld",
                      step_index_ + 1, total_steps_, current_event_.time, current_event_.context_switches);
        SetTextColor(hdc, RGB(51, 65, 85));
        RECT step_rc{12, 38, w - 115, 62};
        DrawTextW(hdc, step_buf, -1, &step_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT badge_rc{std::max(12, w - 108), 39, w - 12, 61};
        HBRUSH badge_br = CreateSolidBrush(eventBadgeColor(current_event_.event_type));
        FillRect(hdc, &badge_rc, badge_br);
        DeleteObject(badge_br);
        SetTextColor(hdc, RGB(255, 255, 255));
        std::wstring ev_w = utf8ToWide(toString(current_event_.event_type));
        DrawTextW(hdc, ev_w.c_str(), -1, &badge_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // Khung CPU dang chay
        RECT cpu_lbl{12, 72, w - 12, 92};
        SetTextColor(hdc, RGB(71, 85, 105));
        SelectObject(hdc, font_text_);
        DrawTextW(hdc, L"CPU \u0111ang th\u1EF1c thi:", -1, &cpu_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT cpu_box{12, 95, w - 12, 137};
        const bool is_idle = (current_event_.running_pid == "IDLE");
        HBRUSH cpu_br = CreateSolidBrush(is_idle ? RGB(226, 232, 240) : colorForPid(current_event_.running_pid));
        FillRect(hdc, &cpu_box, cpu_br);
        DeleteObject(cpu_br);

        SelectObject(hdc, font_bold_);
        SetTextColor(hdc, is_idle ? RGB(71, 85, 105) : RGB(255, 255, 255));
        wchar_t cpu_txt[128];
        if (is_idle) {
            std::swprintf(cpu_txt, 128, L"IDLE (CPU r\u1EA3nh)");
        } else {
            std::wstring pid_w = utf8ToWide(current_event_.running_pid);
            std::swprintf(cpu_txt, 128, L"%ls   (Remaining: %lld)", pid_w.c_str(), current_event_.remaining_time);
        }
        DrawTextW(hdc, cpu_txt, -1, &cpu_box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // Khung Ready Queue
        RECT rq_lbl{12, 148, w - 12, 168};
        SelectObject(hdc, font_text_);
        SetTextColor(hdc, RGB(71, 85, 105));
        DrawTextW(hdc, L"Ready Queue (th\u1EE9 t\u1EF1 \u01B0u ti\u00EAn Min-Heap):", -1, &rq_lbl,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT rq_area{12, 172, w - 12, h - 12};
        HBRUSH rq_bg = CreateSolidBrush(RGB(248, 250, 252));
        FillRect(hdc, &rq_area, rq_bg);
        DeleteObject(rq_bg);

        HPEN rq_pen = CreatePen(PS_SOLID, 1, RGB(203, 213, 225));
        HPEN old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, rq_pen));
        HBRUSH null_br = reinterpret_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
        HBRUSH old_br = reinterpret_cast<HBRUSH>(SelectObject(hdc, null_br));
        Rectangle(hdc, rq_area.left, rq_area.top, rq_area.right, rq_area.bottom);
        SelectObject(hdc, old_br);
        SelectObject(hdc, old_pen);
        DeleteObject(rq_pen);

        if (current_event_.ready_queue.empty()) {
            SetTextColor(hdc, RGB(148, 163, 184));
            DrawTextW(hdc, L"(R\u1ED7ng)", -1, &rq_area, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            int cx = rq_area.left + 8;
            int cy = rq_area.top + 8;
            const int chip_w = 64;
            const int chip_h = 28;
            SelectObject(hdc, font_bold_);

            for (std::size_t i = 0; i < current_event_.ready_queue.size(); ++i) {
                if (cx + chip_w > rq_area.right - 8) {
                    cx = rq_area.left + 8;
                    cy += chip_h + 6;
                    if (cy + chip_h > rq_area.bottom - 4) {
                        RECT more_rc{cx, cy, rq_area.right - 8, rq_area.bottom - 4};
                        SetTextColor(hdc, RGB(71, 85, 105));
                        DrawTextW(hdc, L"...", -1, &more_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);
                        break;
                    }
                }

                RECT chip{cx, cy, cx + chip_w, cy + chip_h};
                const std::string& pid = current_event_.ready_queue[i];
                HBRUSH chip_br = CreateSolidBrush(colorForPid(pid));
                FillRect(hdc, &chip, chip_br);
                DeleteObject(chip_br);

                SetTextColor(hdc, RGB(255, 255, 255));
                std::wstring pid_w = utf8ToWide(pid);
                DrawTextW(hdc, pid_w.c_str(), -1, &chip, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                cx += chip_w + 8;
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
