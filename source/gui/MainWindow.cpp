#include "MainWindow.h"
#include "CsvHandler.h"
#include "Scheduler.h"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <unordered_set>

namespace os_sch::gui {

namespace fs = std::filesystem;

namespace {

constexpr const wchar_t* kMainClassName = L"OS_SCH_02_MainWindow";

enum ControlId : int {
    ID_BTN_LOAD = 101,
    ID_BTN_RUN,
    ID_BTN_RESET,
    ID_BTN_PREV,
    ID_BTN_NEXT,
    ID_BTN_PLAY,
    ID_COMBO_ALGO,
    ID_BTN_EXPORT,
    ID_LBL_STATUS,

    ID_LBL_INPUT,
    ID_LV_INPUT,
    ID_EDIT_PID,
    ID_EDIT_ARR,
    ID_EDIT_BURST,
    ID_BTN_ADD,
    ID_BTN_DEL,

    ID_QUEUE_VIEW,

    ID_LBL_SUMMARY,
    ID_LV_SUMMARY,

    ID_GANTT_VIEW,

    ID_LBL_METRICS,
    ID_LV_METRICS,

    ID_TIMER_PLAY = 9001
};

void addListViewColumn(HWND lv, int col, const wchar_t* title, int width, int fmt = LVCFMT_LEFT) {
    LVCOLUMNW lvc{};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    lvc.fmt = fmt;
    lvc.cx = width;
    lvc.pszText = const_cast<LPWSTR>(title);
    SendMessageW(lv, LVM_INSERTCOLUMNW, static_cast<WPARAM>(col), reinterpret_cast<LPARAM>(&lvc));
}

int insertListViewRow(HWND lv, int row, const std::wstring& first_col) {
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = row;
    item.iSubItem = 0;
    item.pszText = const_cast<LPWSTR>(first_col.c_str());
    return static_cast<int>(SendMessageW(lv, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
}

void setListViewCell(HWND lv, int row, int col, const std::wstring& text) {
    LVITEMW item{};
    item.iSubItem = col;
    item.pszText = const_cast<LPWSTR>(text.c_str());
    SendMessageW(lv, LVM_SETITEMTEXTW, static_cast<WPARAM>(row), reinterpret_cast<LPARAM>(&item));
}

std::wstring formatDouble(double v, int decimals = 2) {
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%.*f", decimals, v);
    return buf;
}

std::wstring formatSignedDouble(double v, int decimals = 2) {
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%+.*f", decimals, v);
    return buf;
}

std::wstring formatInt(long long v) {
    wchar_t buf[64];
    std::swprintf(buf, 64, L"%lld", v);
    return buf;
}

std::wstring getWindowTextString(HWND ctrl) {
    const int len = GetWindowTextLengthW(ctrl);
    if (len <= 0) {
        return L"";
    }
    std::wstring buf(static_cast<std::size_t>(len) + 1, L'\0');
    GetWindowTextW(ctrl, &buf[0], len + 1);
    buf.resize(static_cast<std::size_t>(len));
    return buf;
}

} // namespace

MainWindow::~MainWindow() {
    if (ui_font_) DeleteObject(ui_font_);
    if (ui_bold_font_) DeleteObject(ui_bold_font_);
    if (bg_brush_) DeleteObject(bg_brush_);
}

bool MainWindow::create(int nCmdShow) {
    HINSTANCE hInst = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWindow::wndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kMainClassName;

    if (!RegisterClassExW(&wc)) {
        return false;
    }

    bg_brush_ = CreateSolidBrush(RGB(241, 245, 249));
    ui_font_ = createUiFont(-14, FW_NORMAL);
    ui_bold_font_ = createUiFont(-14, FW_SEMIBOLD);

    hwnd_ = CreateWindowExW(
        0,
        kMainClassName,
        L"OS_SCH_02 \u2014 M\u00F4 ph\u1ECFng & So s\u00E1nh SJF Kh\u00F4ng \u0111\u1ED9c quy\u1EC1n vs SRTF",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        nullptr,
        nullptr,
        hInst,
        this);

    if (!hwnd_) {
        return false;
    }

    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
    return true;
}

int MainWindow::runMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK MainWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }

    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            onCreate();
            return 0;

        case WM_SIZE:
            onSize(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 1020;
            mmi->ptMinTrackSize.y = 660;
            return 0;
        }

        case WM_ERASEBKGND: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            FillRect(hdc, &rc, bg_brush_);
            return 1;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkColor(hdc, RGB(241, 245, 249));
            SetTextColor(hdc, RGB(15, 23, 42));
            return reinterpret_cast<LRESULT>(bg_brush_);
        }

        case WM_COMMAND:
            onCommand(LOWORD(wParam), HIWORD(wParam));
            return 0;

        case WM_TIMER:
            onTimer(wParam);
            return 0;

        case WM_DESTROY:
            stopAutoPlay();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void MainWindow::onCreate() {
    createControls();

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    layoutControls(rc.right - rc.left, rc.bottom - rc.top);

    loadDefaultSampleIfAvailable();
}

void MainWindow::createControls() {
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    auto makeBtn = [&](int id, const wchar_t* text) -> HWND {
        HWND h = CreateWindowExW(
            0, L"BUTTON", text,
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 100, 30, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
        return h;
    };

    auto makeLabel = [&](int id, const wchar_t* text, bool bold = true) -> HWND {
        HWND h = CreateWindowExW(
            0, L"STATIC", text,
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
            0, 0, 100, 22, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold ? ui_bold_font_ : ui_font_), TRUE);
        return h;
    };

    auto makeListView = [&](int id) -> HWND {
        HWND lv = CreateWindowExW(
            WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0, 0, 100, 100, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                     LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        SendMessageW(lv, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
        return lv;
    };

    // Toolbar
    btn_load_ = makeBtn(ID_BTN_LOAD, L"N\u1EA1p CSV...");
    btn_run_ = makeBtn(ID_BTN_RUN, L"Ch\u1EA1y m\u00F4 ph\u1ECFng");
    btn_reset_ = makeBtn(ID_BTN_RESET, L"\u0110\u1EB7t l\u1EA1i");
    btn_prev_ = makeBtn(ID_BTN_PREV, L"< B\u01B0\u1EDBc tr\u01B0\u1EDBc");
    btn_next_ = makeBtn(ID_BTN_NEXT, L"B\u01B0\u1EDBc ti\u1EBFp >");
    btn_play_ = makeBtn(ID_BTN_PLAY, L"T\u1EF1 \u0111\u1ED9ng");
    btn_export_ = makeBtn(ID_BTN_EXPORT, L"Xu\u1EA5t CSV...");

    combo_algo_ = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        0, 0, 140, 120, hwnd_,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_COMBO_ALGO)), hInst, nullptr);
    SendMessageW(combo_algo_, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(combo_algo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Trace: SRTF"));
    SendMessageW(combo_algo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Trace: SJF"));
    SendMessageW(combo_algo_, CB_SETCURSEL, 0, 0);

    lbl_status_ = makeLabel(ID_LBL_STATUS, L"S\u1EB5n s\u00E0ng", false);

    // Input table + inline editor
    lbl_input_ = makeLabel(ID_LBL_INPUT, L"Danh s\u00E1ch ti\u1EBFn tr\u00ECnh Input (CSV)");
    lv_input_ = makeListView(ID_LV_INPUT);
    addListViewColumn(lv_input_, 0, L"Process ID", 110);
    addListViewColumn(lv_input_, 1, L"Arrival Time", 95, LVCFMT_RIGHT);
    addListViewColumn(lv_input_, 2, L"Burst Time", 95, LVCFMT_RIGHT);

    auto makeEdit = [&](int id, const wchar_t* placeholder) -> HWND {
        HWND e = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            0, 0, 60, 26, hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        SendMessageW(e, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
        SendMessageW(e, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(placeholder));
        return e;
    };

    edit_pid_ = makeEdit(ID_EDIT_PID, L"PID (vd P5)");
    edit_arr_ = makeEdit(ID_EDIT_ARR, L"Arrival");
    edit_burst_ = makeEdit(ID_EDIT_BURST, L"Burst");
    btn_add_ = makeBtn(ID_BTN_ADD, L"Th\u00EAm");
    btn_del_ = makeBtn(ID_BTN_DEL, L"X\u00F3a");

    // QueueView
    queue_view_.create(hwnd_, ID_QUEUE_VIEW, 0, 0, 300, 200);

    // Summary table
    lbl_summary_ = makeLabel(ID_LBL_SUMMARY, L"So s\u00E1nh t\u1ED5ng h\u1EE3p SJF vs SRTF");
    lv_summary_ = makeListView(ID_LV_SUMMARY);
    addListViewColumn(lv_summary_, 0, L"Ch\u1EC9 s\u1ED1", 170);
    addListViewColumn(lv_summary_, 1, L"SJF", 85, LVCFMT_RIGHT);
    addListViewColumn(lv_summary_, 2, L"SRTF", 85, LVCFMT_RIGHT);
    addListViewColumn(lv_summary_, 3, L"Ch\u00EAnh (SRTF-SJF)", 120, LVCFMT_RIGHT);

    // Gantt chart
    gantt_view_.create(hwnd_, ID_GANTT_VIEW, 0, 0, 800, 200);

    // Detailed metrics table
    lbl_metrics_ = makeLabel(ID_LBL_METRICS, L"B\u1EA3ng ch\u1EC9 s\u1ED1 chi ti\u1EBFt t\u1EEBng ti\u1EBFn tr\u00ECnh");
    lv_metrics_ = makeListView(ID_LV_METRICS);
    addListViewColumn(lv_metrics_, 0, L"Thu\u1EADt to\u00E1n", 95);
    addListViewColumn(lv_metrics_, 1, L"Process ID", 95);
    addListViewColumn(lv_metrics_, 2, L"Arrival", 80, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 3, L"Burst", 80, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 4, L"Start", 80, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 5, L"Completion", 95, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 6, L"Turnaround", 95, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 7, L"Waiting", 85, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 8, L"Response", 85, LVCFMT_RIGHT);
    addListViewColumn(lv_metrics_, 9, L"Preemptions", 95, LVCFMT_RIGHT);
}

void MainWindow::onSize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    layoutControls(width, height);
}

void MainWindow::layoutControls(int width, int height) {
    const int margin = 12;
    const int gap = 10;

    // Toolbar
    int x = margin;
    const int ty = 10;
    const int bh = 30;
    MoveWindow(btn_load_, x, ty, 102, bh, TRUE); x += 108;
    MoveWindow(btn_run_, x, ty, 118, bh, TRUE); x += 124;
    MoveWindow(btn_reset_, x, ty, 78, bh, TRUE); x += 84;
    MoveWindow(btn_prev_, x, ty, 102, bh, TRUE); x += 108;
    MoveWindow(btn_next_, x, ty, 98, bh, TRUE); x += 104;
    MoveWindow(btn_play_, x, ty, 92, bh, TRUE); x += 98;
    MoveWindow(combo_algo_, x, ty + 2, 125, 120, TRUE); x += 133;
    MoveWindow(btn_export_, x, ty, 100, bh, TRUE); x += 110;
    MoveWindow(lbl_status_, x, ty + 2, std::max(120, width - x - margin), 26, TRUE);

    const int content_top = 50;
    const int avail_h = std::max(450, height - content_top - margin);
    const int upper_h = std::max(230, static_cast<int>(avail_h * 0.38));
    const int gantt_h = std::max(165, static_cast<int>(avail_h * 0.27));
    const int lower_h = std::max(130, avail_h - upper_h - gantt_h - gap * 2);

    const int total_w = width - margin * 2 - gap * 2;
    const int left_w = std::max(300, static_cast<int>(total_w * 0.28));
    const int mid_w = std::max(300, static_cast<int>(total_w * 0.34));
    const int right_w = std::max(320, total_w - left_w - mid_w);

    const int x_left = margin;
    const int x_mid = x_left + left_w + gap;
    const int x_right = x_mid + mid_w + gap;

    // Left: Input table + inline add/delete
    MoveWindow(lbl_input_, x_left, content_top, left_w, 22, TRUE);
    const int editor_h = 28;
    const int lv_in_h = std::max(120, upper_h - 24 - editor_h - 6);
    MoveWindow(lv_input_, x_left, content_top + 24, left_w, lv_in_h, TRUE);

    const int ey = content_top + 24 + lv_in_h + 6;
    const int del_w = 56;
    const int add_w = 60;
    const int fields_w = left_w - del_w - add_w - 16;
    const int pid_w = std::max(70, fields_w * 40 / 100);
    const int num_w = std::max(45, (fields_w - pid_w - 8) / 2);
    int ex = x_left;
    MoveWindow(edit_pid_, ex, ey, pid_w, editor_h, TRUE); ex += pid_w + 4;
    MoveWindow(edit_arr_, ex, ey, num_w, editor_h, TRUE); ex += num_w + 4;
    MoveWindow(edit_burst_, ex, ey, num_w, editor_h, TRUE); ex += num_w + 4;
    MoveWindow(btn_add_, ex, ey, add_w, editor_h, TRUE); ex += add_w + 4;
    MoveWindow(btn_del_, ex, ey, del_w, editor_h, TRUE);

    // Middle: QueueView
    queue_view_.setBounds(x_mid, content_top, mid_w, upper_h);

    // Right: Summary table
    MoveWindow(lbl_summary_, x_right, content_top, right_w, 22, TRUE);
    MoveWindow(lv_summary_, x_right, content_top + 24, right_w, upper_h - 24, TRUE);

    // Middle full-width: Gantt chart
    const int gantt_y = content_top + upper_h + gap;
    gantt_view_.setBounds(margin, gantt_y, width - margin * 2, gantt_h);

    // Bottom full-width: Detailed metrics
    const int metrics_y = gantt_y + gantt_h + gap;
    MoveWindow(lbl_metrics_, margin, metrics_y, width - margin * 2, 22, TRUE);
    MoveWindow(lv_metrics_, margin, metrics_y + 24, width - margin * 2, std::max(80, lower_h - 24), TRUE);
}

void MainWindow::onCommand(WORD id, WORD code) {
    switch (id) {
        case ID_BTN_LOAD:
            onLoadCsvClicked();
            break;
        case ID_BTN_RUN:
            runSimulation();
            break;
        case ID_BTN_RESET:
            resetPlayback();
            break;
        case ID_BTN_PREV:
            stepPrev();
            break;
        case ID_BTN_NEXT:
            stepNext();
            break;
        case ID_BTN_PLAY:
            toggleAutoPlay();
            break;
        case ID_BTN_EXPORT:
            onExportCsvClicked();
            break;
        case ID_BTN_ADD:
            onAddProcessClicked();
            break;
        case ID_BTN_DEL:
            onDeleteProcessClicked();
            break;
        case ID_COMBO_ALGO:
            if (code == CBN_SELCHANGE) {
                stopAutoPlay();
                const LRESULT sel = SendMessageW(combo_algo_, CB_GETCURSEL, 0, 0);
                trace_algo_ = (sel == 1) ? AlgorithmType::SJF_NON_PREEMPTIVE : AlgorithmType::SRTF;
                current_step_ = 0;
                updateStepViews();
            }
            break;
    }
}

void MainWindow::onTimer(UINT_PTR timer_id) {
    if (timer_id != ID_TIMER_PLAY) {
        return;
    }
    const SimulationResult& active = activeTraceResult();
    if (!has_results_ || !trace_recorded_ || active.trace.empty()) {
        stopAutoPlay();
        return;
    }
    if (current_step_ + 1 < active.trace.size()) {
        ++current_step_;
        updateStepViews();
    } else {
        stopAutoPlay();
    }
}

void MainWindow::loadDefaultSampleIfAvailable() {
    for (const char* candidate : {"input/sample_input.csv", "../input/sample_input.csv"}) {
        if (fs::exists(candidate)) {
            loadFromCsvPath(candidate, false);
            return;
        }
    }
    // Neu khong co file tren dia, nap san vi du nho trong bo nho
    input_processes_ = {
        {"P1", 0, 8, 8},
        {"P2", 1, 4, 4},
        {"P3", 2, 9, 9},
        {"P4", 3, 5, 5},
    };
    populateInputList();
    runSimulation();
}

void MainWindow::loadFromCsvPath(const std::string& path, bool show_error_box) {
    std::vector<Process> loaded;
    std::string err;
    if (!CsvHandler::loadProcesses(path, loaded, err)) {
        if (show_error_box) {
            std::wstring msg = utf8ToWide(err);
            MessageBoxW(hwnd_, msg.c_str(), L"L\u1ED7i \u0111\u1ECDc file CSV", MB_OK | MB_ICONERROR);
        }
        return;
    }

    input_processes_ = std::move(loaded);
    populateInputList();
    runSimulation();
}

void MainWindow::onLoadCsvClicked() {
    stopAutoPlay();
    wchar_t file_buf[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"CSV Files (*.csv)\0*.csv\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = L"csv";

    if (GetOpenFileNameW(&ofn)) {
        loadFromCsvPath(wideToUtf8(file_buf), true);
    }
}

void MainWindow::onExportCsvClicked() {
    if (!has_results_) {
        MessageBoxW(hwnd_, L"Ch\u01B0a c\u00F3 k\u1EBFt qu\u1EA3 \u0111\u1EC3 xu\u1EA5t. H\u00E3y ch\u1EA1y m\u00F4 ph\u1ECFng tr\u01B0\u1EDBc.",
                    L"Th\u00F4ng b\u00E1o", MB_OK | MB_ICONINFORMATION);
        return;
    }

    wchar_t file_buf[MAX_PATH] = L"result_metrics.csv";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"CSV Files (*.csv)\0*.csv\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = L"csv";

    if (!GetSaveFileNameW(&ofn)) {
        return;
    }

    const fs::path metrics_path(file_buf);
    const fs::path dir = metrics_path.parent_path();
    const fs::path trace_srtf_path = dir / "execution_trace_srtf.csv";
    const fs::path trace_sjf_path = dir / "execution_trace_sjf.csv";

    std::string err;
    if (!CsvHandler::writeMetrics(metrics_path.string(), {sjf_result_, srtf_result_}, err)) {
        MessageBoxW(hwnd_, utf8ToWide(err).c_str(), L"L\u1ED7i xu\u1EA5t CSV", MB_OK | MB_ICONERROR);
        return;
    }

    if (trace_recorded_) {
        if (!CsvHandler::writeTrace(trace_srtf_path.string(), srtf_result_, err) ||
            !CsvHandler::writeTrace(trace_sjf_path.string(), sjf_result_, err)) {
            MessageBoxW(hwnd_, utf8ToWide(err).c_str(), L"L\u1ED7i xu\u1EA5t Trace CSV", MB_OK | MB_ICONERROR);
            return;
        }
    }

    std::wstring ok_msg = L"\u0110\u00E3 xu\u1EA5t th\u00E0nh c\u00F4ng:\n- " + metrics_path.wstring();
    if (trace_recorded_) {
        ok_msg += L"\n- " + trace_srtf_path.wstring() + L"\n- " + trace_sjf_path.wstring();
    }
    MessageBoxW(hwnd_, ok_msg.c_str(), L"Xu\u1EA5t CSV th\u00E0nh c\u00F4ng", MB_OK | MB_ICONINFORMATION);
}

void MainWindow::onAddProcessClicked() {
    const std::string pid = wideToUtf8(getWindowTextString(edit_pid_));
    const std::string arr_str = wideToUtf8(getWindowTextString(edit_arr_));
    const std::string burst_str = wideToUtf8(getWindowTextString(edit_burst_));

    if (pid.empty() || pid.find(',') != std::string::npos) {
        MessageBoxW(hwnd_, L"Process ID kh\u00F4ng h\u1EE3p l\u1EC7 (kh\u00F4ng r\u1ED7ng, kh\u00F4ng ch\u1EE9a d\u1EA5u ph\u1EA9y).",
                    L"L\u1ED7i nh\u1EADp li\u1EC7u", MB_OK | MB_ICONWARNING);
        return;
    }

    for (const auto& existing : input_processes_) {
        if (existing.process_id == pid) {
            MessageBoxW(hwnd_, L"Process ID \u0111\u00E3 t\u1ED3n t\u1EA1i trong danh s\u00E1ch.",
                        L"Tr\u00F9ng PID", MB_OK | MB_ICONWARNING);
            return;
        }
    }

    long long arr = 0;
    long long burst = 0;
    try {
        std::size_t pos1 = 0;
        std::size_t pos2 = 0;
        arr = std::stoll(arr_str, &pos1, 10);
        burst = std::stoll(burst_str, &pos2, 10);
        if (pos1 != arr_str.size() || pos2 != burst_str.size() || arr < 0 || burst <= 0) {
            throw std::invalid_argument("range");
        }
    } catch (...) {
        MessageBoxW(hwnd_, L"Arrival ph\u1EA3i l\u00E0 s\u1ED1 nguy\u00EAn >= 0 v\u00E0 Burst ph\u1EA3i l\u00E0 s\u1ED1 nguy\u00EAn > 0.",
                    L"L\u1ED7i nh\u1EADp li\u1EC7u", MB_OK | MB_ICONWARNING);
        return;
    }

    Process p;
    p.process_id = pid;
    p.arrival_time = arr;
    p.burst_time = burst;
    p.remaining_time = burst;
    input_processes_.push_back(std::move(p));

    SetWindowTextW(edit_pid_, L"");
    SetWindowTextW(edit_arr_, L"");
    SetWindowTextW(edit_burst_, L"");

    populateInputList();
    runSimulation();
}

void MainWindow::onDeleteProcessClicked() {
    const int sel = static_cast<int>(SendMessageW(lv_input_, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_SELECTED));
    if (sel < 0 || static_cast<std::size_t>(sel) >= input_processes_.size()) {
        return;
    }
    input_processes_.erase(input_processes_.begin() + sel);
    populateInputList();
    if (!input_processes_.empty()) {
        runSimulation();
    } else {
        stopAutoPlay();
        has_results_ = false;
        gantt_view_.clear();
        queue_view_.clear();
        SendMessageW(lv_summary_, LVM_DELETEALLITEMS, 0, 0);
        SendMessageW(lv_metrics_, LVM_DELETEALLITEMS, 0, 0);
        SetWindowTextW(lbl_status_, L"Danh s\u00E1ch tr\u1ED1ng");
    }
}

void MainWindow::runSimulation() {
    stopAutoPlay();
    if (input_processes_.empty()) {
        MessageBoxW(hwnd_, L"Ch\u01B0a c\u00F3 ti\u1EBFn tr\u00ECnh n\u00E0o \u0111\u1EC3 ch\u1EA1y m\u00F4 ph\u1ECFng.",
                    L"Th\u00F4ng b\u00E1o", MB_OK | MB_ICONINFORMATION);
        return;
    }

    trace_recorded_ = (input_processes_.size() <= 1000);
    sjf_result_ = Scheduler::runSJF(input_processes_, trace_recorded_);
    srtf_result_ = Scheduler::runSRTF(input_processes_, trace_recorded_);
    has_results_ = true;
    current_step_ = 0;

    populateSummaryList();
    populateMetricsList();
    gantt_view_.setData(sjf_result_, srtf_result_);
    updateStepViews();
}

void MainWindow::resetPlayback() {
    stopAutoPlay();
    if (!has_results_) {
        return;
    }
    current_step_ = 0;
    updateStepViews();
}

void MainWindow::stepNext() {
    stopAutoPlay();
    const SimulationResult& active = activeTraceResult();
    if (!has_results_ || !trace_recorded_ || active.trace.empty()) {
        return;
    }
    if (current_step_ + 1 < active.trace.size()) {
        ++current_step_;
        updateStepViews();
    }
}

void MainWindow::stepPrev() {
    stopAutoPlay();
    const SimulationResult& active = activeTraceResult();
    if (!has_results_ || !trace_recorded_ || active.trace.empty()) {
        return;
    }
    if (current_step_ > 0) {
        --current_step_;
        updateStepViews();
    }
}

void MainWindow::toggleAutoPlay() {
    if (!has_results_ || !trace_recorded_ || activeTraceResult().trace.empty()) {
        return;
    }
    if (is_playing_) {
        stopAutoPlay();
    } else {
        if (current_step_ + 1 >= activeTraceResult().trace.size()) {
            current_step_ = 0;
            updateStepViews();
        }
        is_playing_ = true;
        SetWindowTextW(btn_play_, L"T\u1EA1m d\u1EEBng");
        SetTimer(hwnd_, ID_TIMER_PLAY, 700, nullptr);
    }
}

void MainWindow::stopAutoPlay() {
    if (is_playing_) {
        KillTimer(hwnd_, ID_TIMER_PLAY);
        is_playing_ = false;
        SetWindowTextW(btn_play_, L"T\u1EF1 \u0111\u1ED9ng");
    }
}

const SimulationResult& MainWindow::activeTraceResult() const {
    return (trace_algo_ == AlgorithmType::SRTF) ? srtf_result_ : sjf_result_;
}

void MainWindow::populateInputList() {
    SendMessageW(lv_input_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(lv_input_, LVM_DELETEALLITEMS, 0, 0);

    const std::size_t display_limit = std::min<std::size_t>(input_processes_.size(), 2000);
    for (std::size_t i = 0; i < display_limit; ++i) {
        const auto& p = input_processes_[i];
        const int row = insertListViewRow(lv_input_, static_cast<int>(i), utf8ToWide(p.process_id));
        setListViewCell(lv_input_, row, 1, formatInt(p.arrival_time));
        setListViewCell(lv_input_, row, 2, formatInt(p.burst_time));
    }

    SendMessageW(lv_input_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(lv_input_, nullptr, TRUE);
}

void MainWindow::populateSummaryList() {
    SendMessageW(lv_summary_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(lv_summary_, LVM_DELETEALLITEMS, 0, 0);

    const auto& s1 = sjf_result_.summary;
    const auto& s2 = srtf_result_.summary;

    auto addRow = [&](int idx, const wchar_t* name, const std::wstring& v1,
                      const std::wstring& v2, const std::wstring& diff) {
        const int r = insertListViewRow(lv_summary_, idx, name);
        setListViewCell(lv_summary_, r, 1, v1);
        setListViewCell(lv_summary_, r, 2, v2);
        setListViewCell(lv_summary_, r, 3, diff);
    };

    addRow(0, L"Avg Waiting Time", formatDouble(s1.avg_waiting_time), formatDouble(s2.avg_waiting_time),
           formatSignedDouble(s2.avg_waiting_time - s1.avg_waiting_time));
    addRow(1, L"Avg Turnaround Time", formatDouble(s1.avg_turnaround_time), formatDouble(s2.avg_turnaround_time),
           formatSignedDouble(s2.avg_turnaround_time - s1.avg_turnaround_time));
    addRow(2, L"Avg Response Time", formatDouble(s1.avg_response_time), formatDouble(s2.avg_response_time),
           formatSignedDouble(s2.avg_response_time - s1.avg_response_time));
    addRow(3, L"Context Switches", formatInt(s1.total_context_switches), formatInt(s2.total_context_switches),
           formatSignedDouble(static_cast<double>(s2.total_context_switches - s1.total_context_switches), 0));
    addRow(4, L"Preemptions", formatInt(s1.total_preemptions), formatInt(s2.total_preemptions),
           formatSignedDouble(static_cast<double>(s2.total_preemptions - s1.total_preemptions), 0));
    addRow(5, L"CPU Utilization (%)", formatDouble(s1.cpu_utilization) + L"%", formatDouble(s2.cpu_utilization) + L"%",
           formatSignedDouble(s2.cpu_utilization - s1.cpu_utilization) + L"%");
    addRow(6, L"Exec Time (ms)", formatDouble(s1.execution_time_ms, 3), formatDouble(s2.execution_time_ms, 3),
           formatSignedDouble(s2.execution_time_ms - s1.execution_time_ms, 3));

    SendMessageW(lv_summary_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(lv_summary_, nullptr, TRUE);
}

void MainWindow::populateMetricsList() {
    SendMessageW(lv_metrics_, WM_SETREDRAW, FALSE, 0);
    SendMessageW(lv_metrics_, LVM_DELETEALLITEMS, 0, 0);

    int row = 0;
    auto appendResult = [&](const SimulationResult& res) {
        const std::wstring algo = utf8ToWide(toString(res.algorithm));
        const std::size_t limit = std::min<std::size_t>(res.processes.size(), 1000);
        for (std::size_t i = 0; i < limit; ++i) {
            const auto& p = res.processes[i];
            const int r = insertListViewRow(lv_metrics_, row++, algo);
            setListViewCell(lv_metrics_, r, 1, utf8ToWide(p.process_id));
            setListViewCell(lv_metrics_, r, 2, formatInt(p.arrival_time));
            setListViewCell(lv_metrics_, r, 3, formatInt(p.burst_time));
            setListViewCell(lv_metrics_, r, 4, formatInt(p.start_time));
            setListViewCell(lv_metrics_, r, 5, formatInt(p.completion_time));
            setListViewCell(lv_metrics_, r, 6, formatInt(p.turnaround_time));
            setListViewCell(lv_metrics_, r, 7, formatInt(p.waiting_time));
            setListViewCell(lv_metrics_, r, 8, formatInt(p.response_time));
            setListViewCell(lv_metrics_, r, 9, formatInt(p.preemptions));
        }
    };

    appendResult(sjf_result_);
    appendResult(srtf_result_);

    SendMessageW(lv_metrics_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(lv_metrics_, nullptr, TRUE);
}

void MainWindow::updateStepViews() {
    if (!has_results_) {
        return;
    }

    if (!trace_recorded_) {
        queue_view_.clear();
        gantt_view_.setCursorTime(0, false);
        wchar_t buf[128];
        std::swprintf(buf, 128, L"N = %zu ti\u1EBFn tr\u00ECnh (ch\u1EBF \u0111\u1ED9 benchmark, t\u1EAFt trace chi ti\u1EBFt)",
                      input_processes_.size());
        SetWindowTextW(lbl_status_, buf);
        return;
    }

    const SimulationResult& active = activeTraceResult();
    if (active.trace.empty()) {
        queue_view_.clear();
        gantt_view_.setCursorTime(0, false);
        return;
    }

    if (current_step_ >= active.trace.size()) {
        current_step_ = active.trace.size() - 1;
    }

    const TraceEvent& ev = active.trace[current_step_];
    queue_view_.setStep(&ev, trace_algo_, current_step_, active.trace.size());
    gantt_view_.setCursorTime(ev.time, true);

    wchar_t buf[128];
    std::swprintf(buf, 128, L"N = %zu  |  B\u01B0\u1EDBc %zu/%zu  |  t = %lld",
                  input_processes_.size(), current_step_ + 1, active.trace.size(), ev.time);
    SetWindowTextW(lbl_status_, buf);
}

} // namespace os_sch::gui
