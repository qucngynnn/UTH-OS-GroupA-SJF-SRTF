# BÁO CÁO ĐỒ ÁN MÔN HỆ ĐIỀU HÀNH
**Đề tài `OS_SCH_02`: Mô phỏng và So sánh Thuật toán Định thời CPU SJF Không độc quyền & SRTF**

- **Học phần:** Hệ điều hành (Mã HP: `125001`) — Trường ĐH Giao thông Vận tải TP.HCM
- **Ngôn ngữ & Nền tảng:** C++17, Desktop Windows (Native Win32 API + GDI)
- **Nhóm thực hiện:** Nhóm A (4 sinh viên)
- **GitHub Repository:** https://github.com/qucngynnn/UTH-OS-GroupA-SJF-SRTF
- **Video Demo (cập nhật trước hạn nộp cuối):** *(Bổ sung đường dẫn Google Drive/YouTube sau khi quay đủ 4 thành viên)*

## Tóm tắt
Báo cáo này trình bày quá trình thiết kế, cài đặt và đánh giá ứng dụng Desktop mô phỏng, so sánh hai thuật toán định thời CPU là **SJF không độc quyền** (Shortest Job First — Non-preemptive) và **SRTF** (Shortest Remaining Time First — Preemptive SJF). Ứng dụng được xây dựng bằng ngôn ngữ C++17 theo kiến trúc tách biệt hoàn toàn giữa lõi thuật toán (`source/core/`), bộ đọc/ghi và kiểm tra dữ liệu CSV (`CsvHandler`) và giao diện Windows gốc (Win32 API + GDI). Nhờ cấu trúc hàng đợi ưu tiên Min-Heap kết hợp bước nhảy theo sự kiện, cả hai thuật toán đều đạt độ phức tạp $O(N \log N)$. Chương trình hỗ trợ vẽ biểu đồ Gantt trực quan, theo dõi hàng đợi sẵn sàng theo từng bước, phát hiện các điểm trưng dụng CPU, đếm số lần chuyển ngữ cảnh và xuất đầy đủ báo cáo chỉ số, nhật ký thực thi ra tệp CSV. Kết quả kiểm chứng trên 6 bộ dữ liệu Test Oracle (12/12 ca `PASS`), 9 trường hợp lỗi đầu vào CSV và thử nghiệm tải lớn đến 50.000 tiến trình đều khẳng định tính đúng đắn và hiệu năng ổn định của giải pháp.

---

## Q1. Mô hình Bài toán Định thời CPU

### 1.1. Định nghĩa bài toán & Trạng thái tiến trình
Định thời CPU (CPU Scheduling) là cơ chế của hệ điều hành nhằm lựa chọn một tiến trình từ hàng đợi sẵn sàng (`Ready Queue`) để cấp phát CPU thực thi nhằm tối ưu các chỉ số hiệu năng như thời gian chờ (`Waiting Time`), thời gian hoàn tất (`Turnaround Time`) và thời gian đáp ứng (`Response Time`).

Trong mô hình mô phỏng của đề tài, mỗi tiến trình (Process Control Block — `Process`) chuyển qua các trạng thái sau:

```mermaid
stateDiagram-v2
    [*] --> New: Nạp từ CSV (arrival_time)
    New --> Ready: Thời điểm t = arrival_time (ARRIVAL)
    Ready --> Running: Được chọn bởi Scheduler (DISPATCH)
    Running --> Ready: Bị trưng dụng bởi SRTF (PREEMPT)
    Running --> Terminated: remaining_time == 0 (COMPLETE)
    Terminated --> [*]
```

### 1.2. Giả định mô hình
1. **Hệ thống đơn nhân (1 CPU):** Tại một thời điểm chỉ có tối đa 1 tiến trình ở trạng thái `Running`, hoặc CPU ở trạng thái `IDLE` khi `Ready Queue` rỗng.
2. **Đơn vị thời gian rời rạc:** `arrival_time` là số nguyên $\ge 0$, `burst_time` là số nguyên $> 0$.
3. **Chi phí chuyển ngữ cảnh (Context Switch):** Mỗi lần nạp một tiến trình từ `Ready Queue` lên CPU (`DISPATCH`) được đếm là 1 lần chuyển ngữ cảnh (`context_switches++`). Thời gian chuyển ngữ cảnh vật lý được giả định bằng $0$ trong trục thời gian mô phỏng nhưng số lần chuyển ngữ cảnh được ghi nhận đầy đủ để đánh giá chi phí đánh đổi.
4. **Không có I/O Blocking:** Mỗi tiến trình chỉ thực hiện một CPU burst liên tục cho đến khi hoàn thành.

### 1.3. Quy tắc xử lý hòa (Tie-breaking Rule) & Điều kiện trưng dụng
Thống nhất giữa mã nguồn C++, bảng tính Test Oracle và báo cáo:
1. **Khóa chính:**
   - Với **SJF Non-preemptive**: ưu tiên tiến trình có `burst_time` nhỏ hơn.
   - Với **SRTF**: ưu tiên tiến trình có `remaining_time` nhỏ hơn.
2. **Khóa phụ 1:** Nếu khóa chính bằng nhau, ưu tiên tiến trình có `arrival_time` nhỏ hơn.
3. **Khóa phụ 2:** Nếu `arrival_time` vẫn bằng nhau, ưu tiên theo **thứ tự từ điển tăng dần** của `process_id` (ví dụ: `P1` chạy trước `P2`).
4. **Điều kiện trưng dụng (Preemption) trong SRTF:** Chỉ ngắt tiến trình đang chạy khi tồn tại tiến trình ở đầu `Ready Queue` thỏa điều kiện nhỏ hơn nghiêm ngặt:
   $$\text{ready\_top.remaining\_time} < \text{current\_proc.remaining\_time}$$
   Nếu bằng nhau (`==`), tiến trình đang chạy tiếp tục giữ CPU để tránh `context switch` dư thừa.

### 1.4. Đặc tả định dạng CSV Input & Output
- **Input CSV (`process_id,arrival_time,burst_time`):** Kiểm tra file rỗng, sai header, thiếu/dư cột, `process_id` rỗng hoặc trùng lặp, `arrival_time < 0`, `burst_time <= 0`, ký tự không phải số nguyên.
- **Output 1 (`result_metrics.csv`):** `algorithm,process_id,arrival_time,burst_time,start_time,completion_time,turnaround_time,waiting_time,response_time,preemptions`.
- **Output 2 (`execution_trace.csv`):** `time,event_type,running_pid,remaining_time,ready_queue,context_switches` với `event_type` $\in \{\text{ARRIVAL}, \text{DISPATCH}, \text{PREEMPT}, \text{COMPLETE}, \text{IDLE}\}$.

---

## Q2. Giải thuật, Cấu trúc Dữ liệu & Giải tay từng bước

### 2.1. Cấu trúc dữ liệu Min-Heap (`std::priority_queue`)
- Danh sách tiến trình ban đầu được sắp xếp theo `(arrival_time, process_id)` tăng dần trong $O(N \log N)$.
- `Ready Queue` sử dụng `std::priority_queue` (Min-Heap) với bộ so sánh 3 tầng `(key, arrival_time, process_id)`:
  - Thao tác thêm tiến trình mới đến (`push`): $O(\log N)$.
  - Thao tác lấy tiến trình ngắn nhất (`top` + `pop`): $O(\log N)$.

### 2.2. Mã giả (Pseudocode)
**SJF Không độc quyền (Non-preemptive):**
```text
Sort processes theo (arrival_time, process_id) tăng dần
current_time = 0, completed = 0, idx = 0, context_switches = 0
while completed < N:
    if ready_queue rỗng và processes[idx].arrival_time > current_time:
        Ghi nhận đoạn IDLE [current_time .. processes[idx].arrival_time]
        current_time = processes[idx].arrival_time
    while idx < N và processes[idx].arrival_time <= current_time:
        ready_queue.push(processes[idx]); idx++
    p = ready_queue.pop(); context_switches++
    p.start_time = current_time
    p.response_time = p.start_time - p.arrival_time
    finish_time = current_time + p.burst_time
    // Ghi nhận ARRIVAL cho các tiến trình đến trong khoảng (current_time, finish_time)
    current_time = finish_time
    p.completion_time = current_time
    p.turnaround_time = p.completion_time - p.arrival_time
    p.waiting_time = p.turnaround_time - p.burst_time
    completed++
```

**SRTF (Preemptive SJF — Nhảy mốc sự kiện):**
```text
Sort processes theo (arrival_time, process_id) tăng dần
current_time = 0, completed = 0, idx = 0, current_proc = NULL
while completed < N:
    if current_proc == NULL và ready_queue rỗng:
        current_time = max(current_time, processes[idx].arrival_time) // IDLE nếu nhảy thời gian
    while idx < N và processes[idx].arrival_time <= current_time:
        ready_queue.push(processes[idx]); idx++
    if current_proc != NULL và !ready_queue.empty():
        if ready_queue.top().remaining_time < current_proc.remaining_time:
            current_proc.preemptions++
            ready_queue.push(current_proc)
            Log PREEMPT; current_proc = NULL
    if current_proc == NULL:
        current_proc = ready_queue.pop(); context_switches++
        if current_proc.first_run:
            current_proc.start_time = current_time
            current_proc.response_time = current_time - current_proc.arrival_time
            current_proc.first_run = false
    next_time = min(current_time + current_proc.remaining_time, next_arrival_time)
    current_proc.remaining_time -= (next_time - current_time)
    current_time = next_time
    if current_proc.remaining_time == 0:
        Tính completion_time, turnaround_time, waiting_time; completed++; current_proc = NULL
```

### 2.3. Giải tay ví dụ chuẩn (`input/sample_input.csv`)
Dữ liệu đầu vào: `P1(0, 8)`, `P2(1, 4)`, `P3(2, 9)`, `P4(3, 5)`.

**Bảng trace thủ công SRTF:**

| Thời điểm `t` | Sự kiện | Đang chạy | Remaining | Ready Queue (theo thứ tự ưu tiên) | Context Switches |
| :---: | :--- | :---: | :---: | :--- | :---: |
| 0 | `ARRIVAL` | `IDLE` | 0 | `P1(8)` | 0 |
| 0 | `DISPATCH` | `P1` | 8 | `-` | 1 |
| 1 | `ARRIVAL` | `P1` | 7 | `P2(4)` | 1 |
| 1 | `PREEMPT` | `P1` | 7 | `P2(4) \| P1(7)` | 1 |
| 1 | `DISPATCH` | `P2` | 4 | `P1(7)` | 2 |
| 2 | `ARRIVAL` | `P2` | 3 | `P1(7) \| P3(9)` | 2 |
| 3 | `ARRIVAL` | `P2` | 2 | `P4(5) \| P1(7) \| P3(9)` | 2 |
| 5 | `COMPLETE` | `P2` | 0 | `P4(5) \| P1(7) \| P3(9)` | 2 |
| 5 | `DISPATCH` | `P4` | 5 | `P1(7) \| P3(9)` | 3 |
| 10 | `COMPLETE` | `P4` | 0 | `P1(7) \| P3(9)` | 3 |
| 10 | `DISPATCH` | `P1` | 7 | `P3(9)` | 4 |
| 17 | `COMPLETE` | `P1` | 0 | `P3(9)` | 4 |
| 17 | `DISPATCH` | `P3` | 9 | `-` | 5 |
| 26 | `COMPLETE` | `P3` | 0 | `-` | 5 |

- **SJF Non-preemptive:** `P1` chạy `[0..8]`, tiếp theo `P2` `[8..12]`, `P4` `[12..17]`, `P3` `[17..26]`. Tổng `CS = 4`, `Preemptions = 0`.

---

## Q3. Chứng minh Tính đúng đắn (Test Oracle & Ca biên)

Chương trình được kiểm chứng tự động bằng bộ unit test (`source/tests/test_main.cpp`) đối chiếu kết quả tính tay (`report/Test_Oracle_OS_SCH_02.csv`) trên 6 kịch bản và 9 ca kiểm tra lỗi định dạng CSV:

| Bộ test | Thuật toán | Expected Avg WT | Actual Avg WT | Expected Avg TAT | Actual Avg TAT | CS (Exp/Act) | Preemptions (Exp/Act) | Kết quả |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `sample_input.csv` | SJF | 7.7500 | 7.7500 | 14.2500 | 14.2500 | 4 / 4 | 0 / 0 | PASS |
| `sample_input.csv` | SRTF | 6.5000 | 6.5000 | 13.0000 | 13.0000 | 5 / 5 | 1 / 1 | PASS |
| `normal.csv` | SJF | 4.4000 | 4.4000 | 8.0000 | 8.0000 | 5 / 5 | 0 / 0 | PASS |
| `normal.csv` | SRTF | 3.4000 | 3.4000 | 7.0000 | 7.0000 | 7 / 7 | 2 / 2 | PASS |
| `same_arrival.csv` | SJF | 6.2000 | 6.2000 | 10.8000 | 10.8000 | 5 / 5 | 0 / 0 | PASS |
| `same_arrival.csv` | SRTF | 6.2000 | 6.2000 | 10.8000 | 10.8000 | 5 / 5 | 0 / 0 | PASS |
| `tie_case.csv` | SJF | 5.8333 | 5.8333 | 8.8333 | 8.8333 | 6 / 6 | 0 / 0 | PASS |
| `tie_case.csv` | SRTF | 5.8333 | 5.8333 | 8.8333 | 8.8333 | 6 / 6 | 0 / 0 | PASS |
| `idle_case.csv` | SJF | 0.7500 | 0.7500 | 4.2500 | 4.2500 | 4 / 4 | 0 / 0 | PASS |
| `idle_case.csv` | SRTF | 0.5000 | 0.5000 | 4.0000 | 4.0000 | 5 / 5 | 1 / 1 | PASS |
| `preemption_case.csv` | SJF | 7.8000 | 7.8000 | 12.2000 | 12.2000 | 5 / 5 | 0 / 0 | PASS |
| `preemption_case.csv` | SRTF | 4.0000 | 4.0000 | 8.4000 | 8.4000 | 8 / 8 | 3 / 3 | PASS |

Ngoài ra, `CsvHandler` từ chối chính xác 8 loại input lỗi (file không tồn tại, file rỗng, chỉ có header, sai header, thiếu cột, trùng `process_id`, `arrival_time < 0`, `burst_time <= 0`, số không hợp lệ) và đọc đúng file CSV có UTF-8 BOM.

---

## Q4. Kiến trúc Thiết kế Tách biệt Core – Parser – GUI

### 4.1. Sơ đồ phân tầng module
Toàn bộ logic thuật toán nằm trong `source/core/` và không phụ thuộc bất kỳ header nào của Windows GUI (`windows.h`), cho phép biên dịch độc lập để kiểm thử đơn vị và tái sử dụng:

```mermaid
flowchart LR
    CSV["CsvHandler\n(Đọc/Kiểm tra CSV & Xuất Trace/Metrics)"] --> Core["Scheduler Core\n(SJF & SRTF Min-Heap, O(N log N))"]
    Core --> Tests["Unit Tests & Benchmark\n(test_main.cpp)"]
    Core --> MainWin["MainWindow (Win32 GUI)\n(Điều khiển Step-by-step & Bảng chỉ số)"]
    MainWin --> Gantt["GanttChartWidget\n(So sánh SJF vs SRTF & đánh dấu Preempt)"]
    MainWin --> Queue["QueueView\n(Trạng thái CPU & Ready Queue theo bước)"]
```

### 4.2. Ảnh chụp minh họa giao diện Desktop & Biểu đồ Gantt
*(Nhóm chụp màn hình cửa sổ `build/os_sch_gui.exe` khi chạy `sample_input.csv` và `preemption_case.csv` ở chế độ từng bước rồi chèn vào đây trước khi xuất PDF/Word.)*

---

## Q5. Đánh giá Hiệu năng & Phân tích Đánh đổi (Trade-off)

### 5.1. Công thức tính chỉ số
- $\text{Turnaround Time} = \text{Completion Time} - \text{Arrival Time}$
- $\text{Waiting Time} = \text{Turnaround Time} - \text{Burst Time}$
- $\text{Response Time} = \text{Start Time} - \text{Arrival Time}$
- $\text{CPU Utilization (\%)} = \dfrac{\sum \text{Burst Time}}{\text{Total Time}} \times 100$

### 5.2. Độ phức tạp thuật toán
- Nhờ thiết kế **bước nhảy theo sự kiện** (không lặp từng tick 1 đơn vị thời gian) kết hợp Min-Heap, cả SJF và SRTF đều đạt độ phức tạp thời gian $O(N \log N)$ và độ phức tạp không gian $O(N)$ (khi tắt `record_trace` ở chế độ benchmark).

### 5.3. So sánh định lượng & Đánh đổi (SJF vs. SRTF)
| Tiêu chí | SJF Không độc quyền | SRTF (Preemptive SJF) | Nhận xét đánh đổi |
| :--- | :--- | :--- | :--- |
| **Waiting Time & TAT trung bình** | Cao hơn khi tiến trình dài đến trước tiến trình ngắn | **Tối ưu nhất** (ví dụ `preemption_case.csv`: Avg WT giảm từ `7.80` xuống `4.00`) | SRTF tránh hiệu ứng đoàn tàu (*Convoy Effect*). |
| **Response Time trung bình** | Chậm với tiến trình mới đến (`7.80` ở `preemption_case.csv`) | Rất nhanh (`0.20` ở `preemption_case.csv`) | Phù hợp hệ thống tương tác cần phản hồi sớm. |
| **Số lần Context Switch** | Tối thiểu đúng bằng $N$ | Tăng thêm bằng đúng số lần `Preemptions` (`8` vs `5`) | Trong OS thật, nhiều context switch làm tăng chi phí lưu/nạp thanh ghi, TLB/cache miss. |
| **Nguy cơ Starvation** | Có (nếu tiến trình ngắn liên tục đến) | Cao hơn SJF (tiến trình dài có thể bị ngắt nhiều lần) | Cần kết hợp cơ chế *Aging* trong hệ điều hành thực tế. |

---

## Q6. Quản lý Dự án, Stress Test, Giới hạn & Tài liệu Tham khảo

### 6.1. Kết quả Stress Test (`std::chrono`, `record_trace = false`)
Đo thực nghiệm bằng `build/os_sch_tests.exe` trên máy Windows (trình biên dịch `g++ -O2 -std=c++17`):

| Quy mô dữ liệu (`N`) | Thời gian chạy SJF | Thời gian chạy SRTF | Số lần Preemption (SRTF) |
| :---: | :---: | :---: | :---: |
| `1,000` tiến trình | `0.355 ms` | `0.257 ms` | `21` |
| `10,000` tiến trình (`stress_10k.csv`) | `4.407 ms` | `5.341 ms` | `214` |
| `50,000` tiến trình | `31.123 ms` | `31.266 ms` | `1,081` |

Kết quả đo ngày 25/12/2026 cho thấy thời gian thực thi tăng gần tuyến tính theo $O(N \log N)$, đáp ứng mượt mà cả với tập dữ liệu $50.000$ tiến trình trong khoảng $31\text{ ms}$.

### 6.2. Giới hạn của mô phỏng so với Hệ điều hành thực tế
1. Chưa tính chi phí thời gian thực của mỗi lần *context switch* vào tổng thời gian hoàn tất.
2. Chưa biết trước chính xác `burst_time` trong hệ điều hành thực (thực tế phải ước lượng bằng trung bình hàm mũ *Exponential Averaging*).
3. Chưa mô phỏng CPU đa nhân (multi-core), trạng thái chờ I/O (`Blocked/Waiting`) và cơ chế *Aging* để chống *Starvation*.

### 6.3. Phân công & Contribution Statement (Nhóm A — 4 thành viên)
| STT | Họ và tên | Vai trò & Nhiệm vụ phụ trách | Tỉ lệ đóng góp |
| :---: | :--- | :--- | :---: |
| 1 | **Nguyễn Tấn Quốc** | Xây dựng cấu trúc dữ liệu tiến trình (PCB), cài đặt lõi thuật toán SJF & SRTF, quản lý mã nguồn GitHub và tổng hợp báo cáo | `35%` |
| 2 | **Võ Tường Thuật** | Thiết kế và lập trình giao diện Desktop Windows (Win32 API + GDI), xử lý đọc/ghi CSV, chạy kiểm thử và đối chiếu kết quả | `35%` |
| 3 | **Nguyễn Trọng Phúc** | Chuẩn bị bộ dữ liệu kiểm thử mẫu, đối chiếu Test Oracle, chạy thử nghiệm các kịch bản và rà soát tài liệu | `15%` |
| 4 | **Nguyễn Văn Thịnh** | Tổng hợp báo cáo tiến độ, xây dựng nội dung trình chiếu PowerPoint và kiểm tra quy cách đóng gói nộp bài | `15%` |

### 6.4. Khai báo sử dụng công cụ AI
Trong quá trình thực hiện bài tập lớn, nhóm có sử dụng công cụ AI hỗ trợ (gợi ý cấu trúc khung mã nguồn mô phỏng, rà soát chính tả/trình bày báo cáo và định dạng tài liệu). Toàn bộ logic thuật toán SJF/SRTF, quy tắc xử lý hòa (tie-breaking), dữ liệu kiểm thử CSV, kết quả đo hiệu năng (`std::chrono`) và bảng đối chiếu Test Oracle đều do nhóm tự biên dịch, chạy kiểm chứng thực tế trên máy cục bộ và nắm rõ nguyên lý hoạt động.

### 6.5. Tài liệu tham khảo
1. Silberschatz, A., Galvin, P. B., & Gagne, G. (2018). *Operating System Concepts* (10th ed.). Wiley. (Chapter 5: CPU Scheduling).
2. Tanenbaum, A. S., & Bos, H. (2015). *Modern Operating Systems* (4th ed.). Pearson. (Chapter 2: Processes and Threads).
3. Arpaci-Dusseau, R. H., & Arpaci-Dusseau, A. C. (2018). *Operating Systems: Three Easy Pieces*. Arpaci-Dusseau Books. (Chapter 7: Scheduling Introduction).
4. Stallings, W. (2018). *Operating Systems: Internals and Design Principles* (9th ed.). Pearson.
5. C++ Reference. *`std::priority_queue` & `std::chrono::steady_clock`*. https://en.cppreference.com/
