#pragma once

#include "GuiUtils.h"
#include "Process.h"

namespace os_sch::gui {

/**
 * @brief Widget hien thi dong trang thai CPU va Ready Queue tai tung buoc thuc thi.
 */
class QueueView {
public:
    QueueView() = default;
    ~QueueView();

    bool create(HWND parent, int id, int x, int y, int width, int height);
    void setBounds(int x, int y, int width, int height);
    HWND handle() const { return hwnd_; }

    void setStep(const TraceEvent* event,
                 AlgorithmType algo,
                 std::size_t step_index,
                 std::size_t total_steps);
    void clear();

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void onPaint();

    HWND hwnd_ = nullptr;
    HFONT font_title_ = nullptr;
    HFONT font_bold_ = nullptr;
    HFONT font_text_ = nullptr;

    bool has_event_ = false;
    TraceEvent current_event_{};
    AlgorithmType algo_ = AlgorithmType::SRTF;
    std::size_t step_index_ = 0;
    std::size_t total_steps_ = 0;
};

} // namespace os_sch::gui
