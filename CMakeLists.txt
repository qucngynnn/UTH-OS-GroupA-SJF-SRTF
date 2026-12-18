cmake_minimum_required(VERSION 3.16)
project(OS_SCH_02_SJF_SRTF VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ==============================================================================
# Core Scheduling Library (Tách biệt hoàn toàn khỏi thư viện GUI)
# ==============================================================================
add_library(os_sch_core STATIC
    source/core/Scheduler.cpp
    source/core/CsvHandler.cpp
)

target_include_directories(os_sch_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/source/core
)

if(MSVC)
    target_compile_options(os_sch_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(os_sch_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ==============================================================================
# Unit Tests & Benchmark (std::chrono)
# ==============================================================================
enable_testing()

add_executable(os_sch_tests
    source/tests/test_main.cpp
)
target_link_libraries(os_sch_tests PRIVATE os_sch_core)
add_test(NAME CoreUnitTests COMMAND os_sch_tests)

# ==============================================================================
# Desktop GUI Application (Native Win32 + GDI + Common Controls v6)
# ==============================================================================
option(BUILD_GUI "Build Windows Desktop GUI application" ON)

if(BUILD_GUI AND WIN32)
    add_executable(os_sch_gui WIN32
        source/gui/main.cpp
        source/gui/MainWindow.cpp
        source/gui/GanttChartWidget.cpp
        source/gui/QueueView.cpp
        source/gui/app.rc
    )

    target_include_directories(os_sch_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/source/gui)
    target_link_libraries(os_sch_gui PRIVATE os_sch_core comctl32 comdlg32 gdi32 user32)

    if(MSVC)
        target_compile_options(os_sch_gui PRIVATE /W4 /utf-8)
    else()
        target_compile_options(os_sch_gui PRIVATE -Wall -Wextra -Wpedantic)
    endif()
elseif(BUILD_GUI)
    message(STATUS "BUILD_GUI chi ho tro Windows (Win32 API).")
endif()
