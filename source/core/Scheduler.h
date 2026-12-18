#pragma once

#include "Process.h"
#include <vector>

namespace os_sch {

/**
 * @brief Bo dinh thoi CPU ho tro SJF Non-preemptive va SRTF Preemptive.
 *
 * Quy tac tie-breaking:
 *   1. burst_time (SJF) hoac remaining_time (SRTF) nho hon
 *   2. arrival_time nho hon
 *   3. process_id theo thu tu tu dien tang dan (vd: P1 < P2)
 */
class Scheduler {
public:
    static SimulationResult run(AlgorithmType algorithm,
                                const std::vector<Process>& input_processes,
                                bool record_trace = true);

    static SimulationResult runSJF(const std::vector<Process>& input_processes,
                                   bool record_trace = true);

    static SimulationResult runSRTF(const std::vector<Process>& input_processes,
                                    bool record_trace = true);
};

} // namespace os_sch
