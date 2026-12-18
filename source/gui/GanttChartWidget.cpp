#include "GanttChartWidget.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace os_sch::gui {

namespace {
constexpr const wchar_t* kGanttClassName = L"OS_SCH_GanttChartWidget";
}

GanttChartWidget::~GanttChartWidget() {
    if (font_title_) DeleteObject(font_title_);
    if (font_label_) DeleteObject(font_label_);
    if (font_small_) DeleteObject(font_small_);
}

bool GanttChartWidget::create(HWND parent, int id, int x, int y, int width, int height) {
    static bool registered = false;
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = GanttChartWidget::wndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = kGanttClassName;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        registered = true;
    }

    font_title_ = createUiFont(-15, FW_SEMIBOLD);
    font_label_ = createUiFont(-13, FW_SEMIBOLD);
    font_small_ = createUiFont(-11, FW_NORMAL);

    hwnd_ = CreateWindowExW(
        0,
        kGanttClassName,
        L"",
        WS_CHILD | WS_VISIBLE | WS_BORDER,
        x, y, width, height,
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        hInst,
        this);
    return hwnd_ != nullptr;
}

void GanttChartWidget::setBounds(int x, int y, int width, int height) {
    if (hwnd_) {
        MoveWindow(hwnd_, x, y, width, height, TRUE);
    }
}

void GanttChartWidget::setData(const SimulationResult& sjf_result, const SimulationResult& srtf_result) {
    sjf_ = sjf_result;
    srtf_ = srtf_result;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void GanttChartWidget::setCursorTime(long long cursor_time, bool show_cursor) {
    cursor_time_ = cursor_time;
    show_cursor_ = show_cursor;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void GanttChartWidget::clear() {
    sjf_ = SimulationResult{};
    srtf_ = SimulationResult{};
    show_cursor_ = false;
    cursor_time_ = 0;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

LRESULT CALLBACK GanttChartWidget::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }

    auto* self = reinterpret_cast<GanttChartWidget*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self && msg == WM_PAINT) {
        self->onPaint();
        return 0;
    }
    if (msg == WM_ERASEBKGND) {
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void GanttChartWidget::drawLane(HDC hdc,
                                const RECT& lane_rect,
                                const wchar_t* title,
                                const SimulationResult& res,
                                long long max_time,
                                bool mark_preemptions) {
    HFONT old_font = reinterpret_cast<HFONT>(SelectObject(hdc, font_label_));
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(30, 41, 59));

    RECT label_rect{lane_rect.left, lane_rect.top, lane_rect.left + 145, lane_rect.bottom};
    DrawTextW(hdc, title, -1, &label_rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const int bar_left = lane_rect.left + 150;
    const int bar_right = lane_rect.right - 20;
    const int bar_width = std::max(1, bar_right - bar_left);
    const int bar_top = lane_rect.top + 8;
    const int bar_bottom = lane_rect.bottom - 8;

    // Nen ranh cua lane
    HBRUSH track_brush = CreateSolidBrush(RGB(241, 245, 249));
    RECT track_rect{bar_left, bar_top, bar_right, bar_bottom};
    FillRect(hdc, &track_rect, track_brush);
    DeleteObject(track_brush);

    HPEN border_pen = CreatePen(PS_SOLID, 1, RGB(203, 213, 225));
    HPEN old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, border_pen));
    HBRUSH null_brush = reinterpret_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
    HBRUSH old_brush = reinterpret_cast<HBRUSH>(SelectObject(hdc, null_brush));
    Rectangle(hdc, bar_left, bar_top, bar_right, bar_bottom);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(border_pen);

    if (max_time <= 0 || res.gantt.empty()) {
        SelectObject(hdc, old_font);
        return;
    }

    auto timeToX = [&](long long t) -> int {
        const double ratio = static_cast<double>(t) / static_cast<double>(max_time);
        return bar_left + static_cast<int>(ratio * static_cast<double>(bar_width) + 0.5);
    };

    for (const auto& seg : res.gantt) {
        const int x1 = timeToX(seg.start_time);
        const int x2 = std::max(x1 + 1, timeToX(seg.end_time));
        RECT seg_rect{x1, bar_top + 1, x2, bar_bottom - 1};

        if (seg.is_idle) {
            HBRUSH idle_brush = CreateHatchBrush(HS_BDIAGONAL, RGB(148, 163, 184));
            SetBkColor(hdc, RGB(226, 232, 240));
            SetBkMode(hdc, OPAQUE);
            FillRect(hdc, &seg_rect, idle_brush);
            DeleteObject(idle_brush);
            SetBkMode(hdc, TRANSPARENT);
        } else {
            HBRUSH seg_brush = CreateSolidBrush(colorForPid(seg.process_id));
            FillRect(hdc, &seg_rect, seg_brush);
            DeleteObject(seg_brush);
        }

        HPEN sep_pen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, sep_pen));
        MoveToEx(hdc, x2, bar_top + 1, nullptr);
        LineTo(hdc, x2, bar_bottom - 1);
        SelectObject(hdc, old_pen);
        DeleteObject(sep_pen);

        if ((x2 - x1) >= 26) {
            std::wstring txt = seg.is_idle ? L"IDLE" : utf8ToWide(seg.process_id);
            SetTextColor(hdc, seg.is_idle ? RGB(71, 85, 105) : RGB(255, 255, 255));
            SelectObject(hdc, (x2 - x1) >= 44 ? font_label_ : font_small_);
            DrawTextW(hdc, txt.c_str(), -1, &seg_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    // Ve diem ngat (PREEMPT) tren bieu do SRTF
    if (mark_preemptions) {
        HPEN preempt_pen = CreatePen(PS_SOLID, 2, RGB(220, 38, 38));
        HBRUSH preempt_brush = CreateSolidBrush(RGB(220, 38, 38));
        for (const auto& ev : res.trace) {
            if (ev.event_type != TraceEventType::PREEMPT) {
                continue;
            }
            const int px = timeToX(ev.time);
            old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, preempt_pen));
            MoveToEx(hdc, px, bar_top - 4, nullptr);
            LineTo(hdc, px, bar_bottom + 3);
            SelectObject(hdc, old_pen);

            POINT tri[3] = {
                {px, bar_top + 1},
                {px - 5, bar_top - 7},
                {px + 5, bar_top - 7}
            };
            old_brush = reinterpret_cast<HBRUSH>(SelectObject(hdc, preempt_brush));
            old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, preempt_pen));
            Polygon(hdc, tri, 3);
            SelectObject(hdc, old_brush);
            SelectObject(hdc, old_pen);
        }
        DeleteObject(preempt_brush);
        DeleteObject(preempt_pen);
    }

    SelectObject(hdc, old_font);
}

void GanttChartWidget::onPaint() {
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
    RECT header_rect{14, 8, w - 340, 32};
    DrawTextW(hdc, L"Bi\u1EC3u \u0111\u1ED3 Gantt So s\u00E1nh SJF Non-preemptive vs SRTF", -1,
              &header_rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Chu thich ben phai tieu de
    SelectObject(hdc, font_small_);
    int lx = std::max(320, w - 335);
    HBRUSH pre_br = CreateSolidBrush(RGB(220, 38, 38));
    RECT pre_dot{lx, 15, lx + 10, 25};
    FillRect(hdc, &pre_dot, pre_br);
    DeleteObject(pre_br);
    SetTextColor(hdc, RGB(185, 28, 28));
    RECT pre_lbl{lx + 15, 10, lx + 125, 30};
    DrawTextW(hdc, L"Preempt (Ng\u1EAFt)", -1, &pre_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    HBRUSH idle_br = CreateHatchBrush(HS_BDIAGONAL, RGB(148, 163, 184));
    RECT idle_dot{lx + 130, 15, lx + 142, 25};
    FillRect(hdc, &idle_dot, idle_br);
    DeleteObject(idle_br);
    SetTextColor(hdc, RGB(71, 85, 105));
    RECT idle_lbl{lx + 147, 10, lx + 215, 30};
    DrawTextW(hdc, L"IDLE", -1, &idle_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    HBRUSH cur_br = CreateSolidBrush(RGB(37, 99, 235));
    RECT cur_dot{lx + 215, 15, lx + 225, 25};
    FillRect(hdc, &cur_dot, cur_br);
    DeleteObject(cur_br);
    SetTextColor(hdc, RGB(37, 99, 235));
    RECT cur_lbl{lx + 230, 10, w - 10, 30};
    DrawTextW(hdc, L"Th\u1EDDi \u0111i\u1EC3m t", -1, &cur_lbl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    const long long max_time = std::max(sjf_.summary.total_time, srtf_.summary.total_time);

    if (max_time <= 0) {
        SelectObject(hdc, font_label_);
        SetTextColor(hdc, RGB(100, 116, 139));
        RECT empty_rc{20, 42, w - 20, h - 20};
        DrawTextW(hdc, L"N\u1EA1p file CSV v\u00E0 nh\u1EA5n \"Ch\u1EA1y m\u00F4 ph\u1ECFng\" \u0111\u1EC3 xem bi\u1EC3u \u0111\u1ED3 Gantt.",
                  -1, &empty_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        const int top_area = 38;
        const int axis_height = 28;
        const int lanes_h = std::max(80, h - top_area - axis_height - 8);
        const int lane_h = lanes_h / 2;

        RECT sjf_rect{14, top_area, w - 10, top_area + lane_h};
        RECT srtf_rect{14, top_area + lane_h + 4, w - 10, top_area + lane_h * 2 + 4};

        drawLane(hdc, sjf_rect, L"SJF (Kh\u00F4ng \u0111\u1ED9c quy\u1EC1n)", sjf_, max_time, false);
        drawLane(hdc, srtf_rect, L"SRTF (Tr\u01B0ng d\u1EE5ng)", srtf_, max_time, true);

        // Truc thoi gian chung
        const int bar_left = 14 + 150;
        const int bar_right = w - 30;
        const int bar_width = std::max(1, bar_right - bar_left);
        const int axis_y = top_area + lane_h * 2 + 10;

        HPEN axis_pen = CreatePen(PS_SOLID, 1, RGB(148, 163, 184));
        HPEN old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, axis_pen));
        MoveToEx(hdc, bar_left, axis_y, nullptr);
        LineTo(hdc, bar_right, axis_y);

        SelectObject(hdc, font_small_);
        SetTextColor(hdc, RGB(71, 85, 105));

        const int max_ticks = std::max(4, bar_width / 48);
        long long tick_step = std::max(1LL, (max_time + max_ticks - 1) / max_ticks);
        if (tick_step > 1 && tick_step < 5) tick_step = 2;
        else if (tick_step >= 5 && tick_step < 10) tick_step = 5;

        for (long long t = 0; t <= max_time; t += tick_step) {
            const double ratio = static_cast<double>(t) / static_cast<double>(max_time);
            const int x = bar_left + static_cast<int>(ratio * static_cast<double>(bar_width) + 0.5);
            MoveToEx(hdc, x, axis_y - 3, nullptr);
            LineTo(hdc, x, axis_y + 4);
            wchar_t buf[32];
            std::swprintf(buf, 32, L"%lld", t);
            RECT tr{x - 20, axis_y + 5, x + 20, axis_y + 22};
            DrawTextW(hdc, buf, -1, &tr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        }
        // Luon hien moc max_time o cuoi truc
        if (max_time % tick_step != 0) {
            MoveToEx(hdc, bar_right, axis_y - 3, nullptr);
            LineTo(hdc, bar_right, axis_y + 4);
            wchar_t buf[32];
            std::swprintf(buf, 32, L"%lld", max_time);
            RECT tr{bar_right - 24, axis_y + 5, bar_right + 24, axis_y + 22};
            DrawTextW(hdc, buf, -1, &tr, DT_CENTER | DT_TOP | DT_SINGLELINE);
        }

        SelectObject(hdc, old_pen);
        DeleteObject(axis_pen);

        // Ve duong con tro thoi gian t hien tai neu dang chay tung buoc
        if (show_cursor_ && cursor_time_ >= 0 && cursor_time_ <= max_time) {
            const double ratio = static_cast<double>(cursor_time_) / static_cast<double>(max_time);
            const int cx = bar_left + static_cast<int>(ratio * static_cast<double>(bar_width) + 0.5);
            HPEN cur_pen = CreatePen(PS_DASH, 1, RGB(37, 99, 235));
            old_pen = reinterpret_cast<HPEN>(SelectObject(hdc, cur_pen));
            MoveToEx(hdc, cx, top_area + 2, nullptr);
            LineTo(hdc, cx, axis_y);
            SelectObject(hdc, old_pen);
            DeleteObject(cur_pen);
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
