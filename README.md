# OS_SCH_02 — So sánh Thuật toán SJF Không độc quyền và SRTF

Đồ án môn **Hệ điều hành** (Mã HP: `125001` — Nhóm A, 4 sinh viên — Ngôn ngữ **C++17** — Ứng dụng Desktop Windows).
- **Repository GitHub:** https://github.com/qucngynnn/UTH-OS-GroupA-SJF-SRTF

## 1. Giới thiệu đề tài
- **Mã đề tài:** `OS_SCH_02`
- **Phạm vi:** Mô phỏng, trực quan hóa và so sánh hiệu năng giữa hai thuật toán định thời CPU:
  1. **SJF Non-preemptive (Shortest Job First — Không độc quyền)**
  2. **SRTF (Shortest Remaining Time First — Preemptive SJF)**
- **Kiến trúc:** Tách biệt hoàn toàn lõi thuật toán (`source/core/`) khỏi giao diện người dùng (`source/gui/`), hỗ trợ đọc/xuất CSV, truy vết từng bước thực thi (trace), đếm số lần chuyển ngữ cảnh (`context_switches`) và số lần trưng dụng (`preemptions`).

---

## 2. Cấu trúc thư mục Repository

```text
OS_SCH_02_SJF_SRTF/
├── README.md                 # Hướng dẫn build/chạy, định dạng CSV, quy tắc tie-breaking
├── CMakeLists.txt            # Cấu hình build CMake (Core, Tests, GUI)
├── .gitignore                # Loại trừ file build tạm
├── source/                   # Mã nguồn C++
│   ├── core/                 # Lõi thuật toán (không phụ thuộc thư viện GUI)
│   │   ├── Process.h         # Struct PCB & cấu trúc dữ liệu kết quả/trace
│   │   ├── Scheduler.h/.cpp  # Cài đặt SJF Non-preemptive & SRTF Preemptive
│   │   └── CsvHandler.h/.cpp # Đọc/kiểm tra input CSV & xuất metrics/trace CSV
│   ├── gui/                  # Giao diện Desktop Windows (Native Win32 API + GDI)
│   │   ├── main.cpp
│   │   ├── MainWindow.h/.cpp
│   │   ├── GanttChartWidget.h/.cpp
│   │   └── QueueView.h/.cpp
│   └── tests/                # Unit test đối chiếu Test Oracle & Benchmark std::chrono
│       └── test_main.cpp
├── input/                    # Bộ dữ liệu CSV mẫu & stress test
│   ├── sample_input.csv
│   ├── normal.csv
│   ├── same_arrival.csv
│   ├── tie_case.csv
│   ├── idle_case.csv
│   ├── preemption_case.csv
│   └── stress_10k.csv
├── output/                   # File CSV kết quả (result_metrics.csv, execution_trace.csv)
└── report/                   # Báo cáo chính thức (8–12 trang) & biểu đồ minh họa
```

---

## 3. Quy tắc xử lý hòa (Tie-breaking Rule)
Thống nhất giữa **Code**, **Test Oracle** và **Báo cáo**:
1. So sánh khóa chính:
   - **SJF Non-preemptive:** `burst_time` nhỏ hơn được ưu tiên trước.
   - **SRTF:** `remaining_time` nhỏ hơn được ưu tiên trước.
2. Nếu khóa chính bằng nhau: ưu tiên tiến trình có `arrival_time` nhỏ hơn.
3. Nếu `arrival_time` vẫn bằng nhau: ưu tiên theo **thứ tự từ điển tăng dần** của `process_id` (ví dụ: `P1` chạy trước `P2`).
4. **Điều kiện trưng dụng (Preemption) ở SRTF:** Chỉ ngắt tiến trình đang chạy khi có tiến trình trong Ready Queue thỏa `ready_top.remaining_time < current_proc.remaining_time` (so sánh nhỏ hơn nghiêm ngặt để tránh context switch dư thừa khi bằng nhau).

---

## 4. Định dạng File CSV Input & Output

### 4.1. Input CSV (`input/*.csv`)
Header bắt buộc:
```csv
process_id,arrival_time,burst_time
P1,0,8
P2,1,4
```
**Kiểm tra dữ liệu hợp lệ:** Chương trình phải báo lỗi rõ ràng nếu:
- Không mở được file hoặc file rỗng / thiếu dòng dữ liệu.
- Sai hoặc thiếu cột so với header `process_id,arrival_time,burst_time`.
- `process_id` rỗng hoặc bị trùng lặp.
- `arrival_time < 0` hoặc không phải số nguyên hợp lệ.
- `burst_time <= 0` hoặc không phải số nguyên hợp lệ.

### 4.2. Output 1 — Bảng chỉ số (`output/result_metrics.csv`)
```csv
algorithm,process_id,arrival_time,burst_time,start_time,completion_time,turnaround_time,waiting_time,response_time,preemptions
```

### 4.3. Output 2 — Nhật ký từng bước (`output/execution_trace.csv`)
```csv
time,event_type,running_pid,remaining_time,ready_queue,context_switches
```
- `event_type` thuộc tập: `ARRIVAL`, `DISPATCH`, `PREEMPT`, `COMPLETE`, `IDLE`.

---

## 5. Hướng dẫn Build & Chạy trên Windows

### Yêu cầu môi trường
- Trình biên dịch C++17 trên Windows: **MinGW-w64 / MSYS2 (`g++` + `windres`)** hoặc **MSVC (Visual Studio 2019/2022)**.
- **CMake >= 3.16** (tùy chọn; ứng dụng GUI dùng **Native Win32 + GDI + Common Controls v6** nên biên dịch thành file `.exe` độc lập không cần cài đặt thêm Qt hay DLL ngoài).

### Cách 1: Build bằng CMake
```powershell
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
.\build\os_sch_gui.exe
```

### Cách 2: Biên dịch trực tiếp bằng `g++` (MSYS2 / MinGW)
> **Lưu ý trên Windows:** Hãy `cd` vào đúng thư mục `OS_SCH_02_SJF_SRTF` và dùng đường dẫn tương đối nếu thư mục cha có dấu tiếng Việt (tránh lỗi `ld.exe` không mở được đường dẫn Unicode).

```powershell
mkdir build -Force | Out-Null

# 1. Build và chạy Unit Test + Benchmark
g++ -std=c++17 -O2 -Wall -Wextra -Isource/core source/core/Scheduler.cpp source/core/CsvHandler.cpp source/tests/test_main.cpp -o build/os_sch_tests.exe
.\build\os_sch_tests.exe

# 2. Build và chạy ứng dụng Desktop GUI (bản độc lập -static không cần DLL ngoài)
windres source/gui/app.rc -O coff -o build/app_res.o
g++ -std=c++17 -O2 -Wall -Wextra -mwindows -static -Isource/core -Isource/gui source/core/Scheduler.cpp source/core/CsvHandler.cpp source/gui/main.cpp source/gui/MainWindow.cpp source/gui/GanttChartWidget.cpp source/gui/QueueView.cpp build/app_res.o -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -o build/os_sch_gui.exe
.\build\os_sch_gui.exe
```

> **Lưu ý Windows SmartScreen:** Khi mở file `.exe` chưa ký số trên Windows 10/11, nếu hiện thông báo *"Windows protected your PC"*, nhấn **`More info` → `Run anyway`** để chạy ứng dụng.

---

## 6. Báo cáo & Test Oracle (`report/`)
- [report/Bao_Cao_OS_SCH_02.docx](report/Bao_Cao_OS_SCH_02.docx) & [report/Bao_Cao_OS_SCH_02.md](report/Bao_Cao_OS_SCH_02.md): Báo cáo hoàn chỉnh theo checklist Q1–Q6 (trang bìa, mô hình, pseudocode, giải tay, kiến trúc, trade-off, stress test và tài liệu tham khảo).
- [report/Test_Oracle_OS_SCH_02.csv](report/Test_Oracle_OS_SCH_02.csv): Bảng đối chiếu Expected vs. Actual cho 6 bộ test (mở trực tiếp bằng Microsoft Excel).

---

## 7. Phân công Nhóm A (4 Thành viên)
| STT | Họ và tên | Vai trò & Phạm vi phụ trách | Tỉ lệ đóng góp |
| :---: | :--- | :--- | :---: |
| 1 | **Nguyễn Tấn Quốc** | Xây dựng cấu trúc dữ liệu tiến trình (PCB), cài đặt lõi thuật toán SJF & SRTF, quản lý mã nguồn GitHub và tổng hợp báo cáo | `35%` |
| 2 | **Võ Tường Thuật** | Thiết kế và lập trình giao diện Desktop Windows (Win32 API + GDI), xử lý đọc/ghi CSV, chạy kiểm thử và đối chiếu kết quả | `35%` |
| 3 | **Nguyễn Trọng Phúc** | Chuẩn bị bộ dữ liệu kiểm thử mẫu, đối chiếu Test Oracle, chạy thử nghiệm các kịch bản và rà soát tài liệu | `15%` |
| 4 | **Nguyễn Văn Thịnh** | Tổng hợp báo cáo tiến độ, xây dựng nội dung trình chiếu PowerPoint và kiểm tra quy cách đóng gói nộp bài | `15%` |
