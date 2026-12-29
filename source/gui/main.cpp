#include "MainWindow.h"

#include <commctrl.h>

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int nCmdShow) {
    SetProcessDPIAware();

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    os_sch::gui::MainWindow window;
    if (!window.create(nCmdShow)) {
        MessageBoxW(nullptr, L"Kh\u00F4ng th\u1EC3 kh\u1EDFi t\u1EA1o c\u1EEDa s\u1ED5 \u1EE9ng d\u1EE5ng.",
                    L"L\u1ED7i kh\u1EDFi t\u1EA1o", MB_OK | MB_ICONERROR);
        return 1;
    }

    return window.runMessageLoop();
}
