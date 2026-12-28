#pragma once

#include "GanttChartWidget.h"
#include "GuiUtils.h"
#include "Process.h"
#include "QueueView.h"

#include <vector>

namespace os_sch::gui {

/**
 * @brief Cua so chinh cua ung dung Desktop OS_SCH_02 (Win32 + GDI).
 */
class MainWindow {
public:
    MainWindow() = default;
    ~MainWindow();

    bool create(int nCmdShow);
    int runMessageLoop();

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void onCreate();
    void onPaint();
    void onDrawItem(const DRAWITEMSTRUCT* dis);
    void onSize(int width, int height);
    void onCommand(WORD id, WORD code);
    void onTimer(UINT_PTR timer_id);

    void createControls();
    void layoutControls(int width, int height);
    void updateListViewColumns();

    void loadDefaultSampleIfAvailable();
    void loadFromCsvPath(const std::string& path, bool show_error_box);
    void onLoadCsvClicked();
    void onExportCsvClicked();
    void onAddProcessClicked();
    void onDeleteProcessClicked();

    void runSimulation();
    void resetPlayback();
    void stepNext();
    void stepPrev();
    void toggleAutoPlay();
    void stopAutoPlay();

    void populateInputList();
    void populateSummaryList();
    void populateMetricsList();
    void updateStepViews();

    const SimulationResult& activeTraceResult() const;

    HWND hwnd_ = nullptr;
    HFONT ui_font_ = nullptr;
    HFONT ui_bold_font_ = nullptr;
    HFONT ui_title_font_ = nullptr;
    HBRUSH bg_brush_ = nullptr;
    HBRUSH card_brush_ = nullptr;

    // Card bounding rects (ve trong WM_PAINT)
    RECT rect_toolbar_{};
    RECT rect_card_input_{};
    RECT rect_card_summary_{};
    RECT rect_card_metrics_{};

    // Toolbar controls
    HWND btn_load_ = nullptr;
    HWND btn_run_ = nullptr;
    HWND btn_reset_ = nullptr;
    HWND btn_prev_ = nullptr;
    HWND btn_next_ = nullptr;
    HWND btn_play_ = nullptr;
    HWND combo_algo_ = nullptr;
    HWND btn_export_ = nullptr;
    HWND lbl_status_ = nullptr;

    // Input panel
    HWND lbl_input_ = nullptr;
    HWND lv_input_ = nullptr;
    HWND edit_pid_ = nullptr;
    HWND edit_arr_ = nullptr;
    HWND edit_burst_ = nullptr;
    HWND btn_add_ = nullptr;
    HWND btn_del_ = nullptr;

    // Summary panel
    HWND lbl_summary_ = nullptr;
    HWND lv_summary_ = nullptr;

    // Detailed metrics panel
    HWND lbl_metrics_ = nullptr;
    HWND lv_metrics_ = nullptr;

    // Custom GDI widgets
    QueueView queue_view_;
    GanttChartWidget gantt_view_;

    // Simulation state
    std::vector<Process> input_processes_;
    SimulationResult sjf_result_;
    SimulationResult srtf_result_;
    bool has_results_ = false;
    bool trace_recorded_ = true;
    AlgorithmType trace_algo_ = AlgorithmType::SRTF;
    std::size_t current_step_ = 0;
    bool is_playing_ = false;
};

} // namespace os_sch::gui
