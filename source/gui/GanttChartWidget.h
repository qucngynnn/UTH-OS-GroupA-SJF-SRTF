#pragma once

#include "GuiUtils.h"
#include "Process.h"

namespace os_sch::gui {

/**
 * @brief Widget ve Bieu do Gantt so sanh truc quan SJF Non-preemptive vs SRTF.
 *        Ho tro danh dau diem ngat (PREEMPT) va con tro thoi gian khi chay tung buoc.
 */
class GanttChartWidget {
public:
    GanttChartWidget() = default;
    ~GanttChartWidget();

    bool create(HWND parent, int id, int x, int y, int width, int height);
    void setBounds(int x, int y, int width, int height);
    HWND handle() const { return hwnd_; }

    void setData(const SimulationResult& sjf_result, const SimulationResult& srtf_result);
    void setCursorTime(long long cursor_time, bool show_cursor);
    void clear();

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void onPaint();
    void drawLane(HDC hdc,
                  const RECT& lane_rect,
                  const wchar_t* title,
                  const SimulationResult& res,
                  long long max_time,
                  bool mark_preemptions);

    HWND hwnd_ = nullptr;
    HFONT font_title_ = nullptr;
    HFONT font_label_ = nullptr;
    HFONT font_small_ = nullptr;

    SimulationResult sjf_;
    SimulationResult srtf_;
    long long cursor_time_ = 0;
    bool show_cursor_ = false;
};

} // namespace os_sch::gui
