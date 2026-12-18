#include "Scheduler.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <numeric>
#include <queue>
#include <vector>

namespace os_sch {

namespace {

/**
 * @brief So sanh thu tu den ban dau cua cac tien trinh:
 *        arrival_time nho hon -> process_id theo thu tu tu dien tang dan.
 */
struct ArrivalOrderCompare {
    const std::vector<Process>& procs;
    bool operator()(std::size_t a, std::size_t b) const {
        if (procs[a].arrival_time != procs[b].arrival_time) {
            return procs[a].arrival_time < procs[b].arrival_time;
        }
        return procs[a].process_id < procs[b].process_id;
    }
};

/**
 * @brief Comparator cho Min-Heap (priority_queue tra ve true neu 'a' co do uu tien THAP hon 'b').
 *        Khoa chinh: remaining_time (SRTF) hoac burst_time (SJF, luc chua chay remaining == burst).
 */
struct ReadyHeapCompare {
    const std::vector<Process>& procs;
    bool use_remaining = false;

    bool operator()(std::size_t a, std::size_t b) const {
        const long long key_a = use_remaining ? procs[a].remaining_time : procs[a].burst_time;
        const long long key_b = use_remaining ? procs[b].remaining_time : procs[b].burst_time;
        if (key_a != key_b) {
            return key_a > key_b;
        }
        if (procs[a].arrival_time != procs[b].arrival_time) {
            return procs[a].arrival_time > procs[b].arrival_time;
        }
        return procs[a].process_id > procs[b].process_id;
    }
};

using ReadyHeap = std::priority_queue<std::size_t, std::vector<std::size_t>, ReadyHeapCompare>;

std::vector<std::string> snapshotReadyQueue(ReadyHeap heap_copy, const std::vector<Process>& procs) {
    std::vector<std::string> ids;
    ids.reserve(heap_copy.size());
    while (!heap_copy.empty()) {
        ids.push_back(procs[heap_copy.top()].process_id);
        heap_copy.pop();
    }
    return ids;
}

void appendGanttSegment(std::vector<GanttSegment>& gantt,
                        const std::string& pid,
                        long long start,
                        long long end,
                        bool is_idle) {
    if (end <= start) {
        return;
    }
    if (!gantt.empty() && gantt.back().is_idle == is_idle &&
        gantt.back().process_id == pid && gantt.back().end_time == start) {
        gantt.back().end_time = end;
        return;
    }
    gantt.push_back(GanttSegment{pid, start, end, is_idle});
}

void computeSummary(SimulationResult& result,
                    long long total_context_switches,
                    long long total_preemptions,
                    long long total_time,
                    double exec_ms) {
    const std::size_t n = result.processes.size();
    result.summary.total_context_switches = total_context_switches;
    result.summary.total_preemptions = total_preemptions;
    result.summary.total_time = total_time;
    result.summary.execution_time_ms = exec_ms;

    if (n == 0) {
        return;
    }

    double sum_wait = 0.0;
    double sum_tat = 0.0;
    double sum_resp = 0.0;
    long long sum_burst = 0;

    for (const auto& p : result.processes) {
        sum_wait += static_cast<double>(p.waiting_time);
        sum_tat += static_cast<double>(p.turnaround_time);
        sum_resp += static_cast<double>(p.response_time);
        sum_burst += p.burst_time;
    }

    const double dn = static_cast<double>(n);
    result.summary.avg_waiting_time = sum_wait / dn;
    result.summary.avg_turnaround_time = sum_tat / dn;
    result.summary.avg_response_time = sum_resp / dn;
    result.summary.cpu_utilization =
        (total_time > 0) ? (static_cast<double>(sum_burst) / static_cast<double>(total_time) * 100.0) : 0.0;
}

} // namespace

SimulationResult Scheduler::run(AlgorithmType algorithm,
                                const std::vector<Process>& input_processes,
                                bool record_trace) {
    if (algorithm == AlgorithmType::SJF_NON_PREEMPTIVE) {
        return runSJF(input_processes, record_trace);
    }
    return runSRTF(input_processes, record_trace);
}

SimulationResult Scheduler::runSJF(const std::vector<Process>& input_processes, bool record_trace) {
    const auto t_start = std::chrono::steady_clock::now();

    SimulationResult result;
    result.algorithm = AlgorithmType::SJF_NON_PREEMPTIVE;
    result.processes = input_processes;

    const std::size_t n = result.processes.size();
    if (n == 0) {
        const auto t_end = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
        computeSummary(result, 0, 0, 0, ms);
        return result;
    }

    for (auto& p : result.processes) {
        p.remaining_time = p.burst_time;
        p.first_run = true;
        p.start_time = -1;
        p.completion_time = 0;
        p.turnaround_time = 0;
        p.waiting_time = 0;
        p.response_time = 0;
        p.preemptions = 0;
    }

    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), ArrivalOrderCompare{result.processes});

    ReadyHeap ready_queue(ReadyHeapCompare{result.processes, false});

    long long current_time = 0;
    std::size_t completed = 0;
    std::size_t idx = 0;
    long long context_switches = 0;

    while (completed < n) {
        if (ready_queue.empty() && idx < n && result.processes[order[idx]].arrival_time > current_time) {
            const long long next_arrival = result.processes[order[idx]].arrival_time;
            appendGanttSegment(result.gantt, "IDLE", current_time, next_arrival, true);
            if (record_trace) {
                result.trace.push_back(TraceEvent{
                    current_time,
                    TraceEventType::IDLE,
                    "IDLE",
                    0,
                    {},
                    context_switches
                });
            }
            current_time = next_arrival;
        }

        bool any_arrived = false;
        while (idx < n && result.processes[order[idx]].arrival_time <= current_time) {
            ready_queue.push(order[idx]);
            ++idx;
            any_arrived = true;
        }
        if (any_arrived && record_trace) {
            result.trace.push_back(TraceEvent{
                current_time,
                TraceEventType::ARRIVAL,
                "IDLE",
                0,
                snapshotReadyQueue(ready_queue, result.processes),
                context_switches
            });
        }

        if (ready_queue.empty()) {
            continue;
        }

        const std::size_t p_idx = ready_queue.top();
        ready_queue.pop();
        ++context_switches;

        Process& p = result.processes[p_idx];
        p.start_time = current_time;
        p.response_time = p.start_time - p.arrival_time;
        p.first_run = false;

        if (record_trace) {
            result.trace.push_back(TraceEvent{
                current_time,
                TraceEventType::DISPATCH,
                p.process_id,
                p.remaining_time,
                snapshotReadyQueue(ready_queue, result.processes),
                context_switches
            });
        }

        const long long finish_time = current_time + p.burst_time;

        // Ghi nhan cac tien trinh den trong khi p dang chay doc quyen (neu thoi diem den < finish_time)
        while (idx < n && result.processes[order[idx]].arrival_time < finish_time) {
            const long long arr_time = result.processes[order[idx]].arrival_time;
            while (idx < n && result.processes[order[idx]].arrival_time == arr_time) {
                ready_queue.push(order[idx]);
                ++idx;
            }
            if (record_trace) {
                result.trace.push_back(TraceEvent{
                    arr_time,
                    TraceEventType::ARRIVAL,
                    p.process_id,
                    finish_time - arr_time,
                    snapshotReadyQueue(ready_queue, result.processes),
                    context_switches
                });
            }
        }

        appendGanttSegment(result.gantt, p.process_id, current_time, finish_time, false);
        current_time = finish_time;
        p.remaining_time = 0;
        p.completion_time = current_time;
        p.turnaround_time = p.completion_time - p.arrival_time;
        p.waiting_time = p.turnaround_time - p.burst_time;
        ++completed;

        if (record_trace) {
            result.trace.push_back(TraceEvent{
                current_time,
                TraceEventType::COMPLETE,
                p.process_id,
                0,
                snapshotReadyQueue(ready_queue, result.processes),
                context_switches
            });
        }
    }

    const auto t_end = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    computeSummary(result, context_switches, 0, current_time, ms);
    return result;
}

SimulationResult Scheduler::runSRTF(const std::vector<Process>& input_processes, bool record_trace) {
    const auto t_start = std::chrono::steady_clock::now();

    SimulationResult result;
    result.algorithm = AlgorithmType::SRTF;
    result.processes = input_processes;

    const std::size_t n = result.processes.size();
    if (n == 0) {
        const auto t_end = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
        computeSummary(result, 0, 0, 0, ms);
        return result;
    }

    for (auto& p : result.processes) {
        p.remaining_time = p.burst_time;
        p.first_run = true;
        p.start_time = -1;
        p.completion_time = 0;
        p.turnaround_time = 0;
        p.waiting_time = 0;
        p.response_time = 0;
        p.preemptions = 0;
    }

    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), ArrivalOrderCompare{result.processes});

    ReadyHeap ready_queue(ReadyHeapCompare{result.processes, true});

    long long current_time = 0;
    std::size_t completed = 0;
    std::size_t idx = 0;
    long long context_switches = 0;
    long long total_preemptions = 0;

    bool has_running = false;
    std::size_t current_idx = 0;
    long long segment_start = 0;

    while (completed < n) {
        if (!has_running && ready_queue.empty() && idx < n &&
            result.processes[order[idx]].arrival_time > current_time) {
            const long long next_arrival = result.processes[order[idx]].arrival_time;
            appendGanttSegment(result.gantt, "IDLE", current_time, next_arrival, true);
            if (record_trace) {
                result.trace.push_back(TraceEvent{
                    current_time,
                    TraceEventType::IDLE,
                    "IDLE",
                    0,
                    {},
                    context_switches
                });
            }
            current_time = next_arrival;
        }

        bool any_arrived = false;
        while (idx < n && result.processes[order[idx]].arrival_time <= current_time) {
            ready_queue.push(order[idx]);
            ++idx;
            any_arrived = true;
        }

        if (any_arrived && record_trace) {
            result.trace.push_back(TraceEvent{
                current_time,
                TraceEventType::ARRIVAL,
                has_running ? result.processes[current_idx].process_id : "IDLE",
                has_running ? result.processes[current_idx].remaining_time : 0,
                snapshotReadyQueue(ready_queue, result.processes),
                context_switches
            });
        }

        // Kiem tra dieu kien trung dung (Preemption): chi ngat khi nho hon nghiem ngat
        if (has_running && !ready_queue.empty()) {
            const std::size_t top_idx = ready_queue.top();
            if (result.processes[top_idx].remaining_time < result.processes[current_idx].remaining_time) {
                appendGanttSegment(
                    result.gantt,
                    result.processes[current_idx].process_id,
                    segment_start,
                    current_time,
                    false
                );

                ++result.processes[current_idx].preemptions;
                ++total_preemptions;
                ready_queue.push(current_idx);

                if (record_trace) {
                    result.trace.push_back(TraceEvent{
                        current_time,
                        TraceEventType::PREEMPT,
                        result.processes[current_idx].process_id,
                        result.processes[current_idx].remaining_time,
                        snapshotReadyQueue(ready_queue, result.processes),
                        context_switches
                    });
                }
                has_running = false;
            }
        }

        if (!has_running) {
            if (ready_queue.empty()) {
                continue;
            }
            current_idx = ready_queue.top();
            ready_queue.pop();
            has_running = true;
            ++context_switches;
            segment_start = current_time;

            Process& cur = result.processes[current_idx];
            if (cur.first_run) {
                cur.first_run = false;
                cur.start_time = current_time;
                cur.response_time = current_time - cur.arrival_time;
            }

            if (record_trace) {
                result.trace.push_back(TraceEvent{
                    current_time,
                    TraceEventType::DISPATCH,
                    cur.process_id,
                    cur.remaining_time,
                    snapshotReadyQueue(ready_queue, result.processes),
                    context_switches
                });
            }
        }

        // Nhay dong ho toi su kien ke tiep: hoan thanh tien trinh hien tai hoac co tien trinh moi den
        Process& cur = result.processes[current_idx];
        const long long finish_time = current_time + cur.remaining_time;
        const long long next_arrival =
            (idx < n) ? result.processes[order[idx]].arrival_time : std::numeric_limits<long long>::max();
        const long long next_time = std::min(finish_time, next_arrival);
        const long long elapsed = next_time - current_time;

        cur.remaining_time -= elapsed;
        current_time = next_time;

        if (cur.remaining_time == 0) {
            appendGanttSegment(result.gantt, cur.process_id, segment_start, current_time, false);
            cur.completion_time = current_time;
            cur.turnaround_time = cur.completion_time - cur.arrival_time;
            cur.waiting_time = cur.turnaround_time - cur.burst_time;
            ++completed;

            if (record_trace) {
                result.trace.push_back(TraceEvent{
                    current_time,
                    TraceEventType::COMPLETE,
                    cur.process_id,
                    0,
                    snapshotReadyQueue(ready_queue, result.processes),
                    context_switches
                });
            }
            has_running = false;
        }
    }

    const auto t_end = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    computeSummary(result, context_switches, total_preemptions, current_time, ms);
    return result;
}

} // namespace os_sch
