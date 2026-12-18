#pragma once

#include <string>
#include <vector>

namespace os_sch {

enum class AlgorithmType {
    SJF_NON_PREEMPTIVE,
    SRTF
};

enum class TraceEventType {
    ARRIVAL,
    DISPATCH,
    PREEMPT,
    COMPLETE,
    IDLE
};

inline std::string toString(AlgorithmType algo) {
    return algo == AlgorithmType::SJF_NON_PREEMPTIVE ? "SJF" : "SRTF";
}

inline std::string toString(TraceEventType eventType) {
    switch (eventType) {
        case TraceEventType::ARRIVAL:  return "ARRIVAL";
        case TraceEventType::DISPATCH: return "DISPATCH";
        case TraceEventType::PREEMPT:  return "PREEMPT";
        case TraceEventType::COMPLETE: return "COMPLETE";
        case TraceEventType::IDLE:     return "IDLE";
    }
    return "UNKNOWN";
}

/**
 * @brief Process Control Block (PCB) mo phong cho thuat toan dinh thoi CPU.
 */
struct Process {
    std::string process_id;
    long long arrival_time = 0;
    long long burst_time = 0;

    // Trang thai runtime
    long long remaining_time = 0;
    bool first_run = true;

    // Chi so ket qua (Metrics)
    long long start_time = -1;
    long long completion_time = 0;
    long long turnaround_time = 0;
    long long waiting_time = 0;
    long long response_time = 0;
    int preemptions = 0;
};

/**
 * @brief Mot dong nhat ky thuc thi theo tung moc su kien (output/execution_trace.csv).
 */
struct TraceEvent {
    long long time = 0;
    TraceEventType event_type = TraceEventType::IDLE;
    std::string running_pid = "IDLE";
    long long remaining_time = 0;
    std::vector<std::string> ready_queue;
    long long context_switches = 0;
};

/**
 * @brief Mot doan thuc thi lien tuc tren bieu do Gantt.
 */
struct GanttSegment {
    std::string process_id; // "IDLE" neu CPU ranh
    long long start_time = 0;
    long long end_time = 0;
    bool is_idle = false;
};

/**
 * @brief Tong hop chi so hieu nang cua mot lan chay thuat toan.
 */
struct SimulationSummary {
    double avg_waiting_time = 0.0;
    double avg_turnaround_time = 0.0;
    double avg_response_time = 0.0;
    long long total_context_switches = 0;
    long long total_preemptions = 0;
    long long total_time = 0;
    double cpu_utilization = 0.0;
    double execution_time_ms = 0.0; // Thoi gian do bang std::chrono
};

/**
 * @brief Ket qua day du cua mot lan mo phong SJF hoac SRTF.
 */
struct SimulationResult {
    AlgorithmType algorithm = AlgorithmType::SJF_NON_PREEMPTIVE;
    std::vector<Process> processes;
    std::vector<TraceEvent> trace;
    std::vector<GanttSegment> gantt;
    SimulationSummary summary;
};

} // namespace os_sch
