#pragma once

#include "Process.h"
#include <string>
#include <vector>

namespace os_sch {

/**
 * @brief Doc/kiem tra du lieu CSV input va xuat ket qua metrics/trace ra CSV.
 */
class CsvHandler {
public:
    static bool loadProcesses(const std::string& file_path,
                              std::vector<Process>& out_processes,
                              std::string& out_error);

    static bool writeMetrics(const std::string& file_path,
                             const std::vector<SimulationResult>& results,
                             std::string& out_error);

    static bool writeTrace(const std::string& file_path,
                           const SimulationResult& result,
                           std::string& out_error);
};

} // namespace os_sch
