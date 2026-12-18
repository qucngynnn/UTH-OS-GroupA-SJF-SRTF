#include "CsvHandler.h"
#include "Scheduler.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace os_sch;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << '\n';
        ++g_failures;
    }
}

void checkNear(double actual, double expected, const std::string& msg, double eps = 1e-6) {
    if (std::fabs(actual - expected) > eps) {
        std::cerr << "[FAIL] " << msg << " (expected=" << expected << ", actual=" << actual << ")\n";
        ++g_failures;
    }
}

const Process* findProcess(const SimulationResult& res, const std::string& pid) {
    for (const auto& p : res.processes) {
        if (p.process_id == pid) {
            return &p;
        }
    }
    return nullptr;
}

void verifyInvariants(const SimulationResult& res, const std::string& label) {
    for (const auto& p : res.processes) {
        check(p.start_time >= p.arrival_time, label + " start >= arrival for " + p.process_id);
        check(p.completion_time >= p.start_time + p.burst_time, label + " completion >= start + burst for " + p.process_id);
        check(p.turnaround_time == p.completion_time - p.arrival_time, label + " TAT formula for " + p.process_id);
        check(p.waiting_time == p.turnaround_time - p.burst_time, label + " WT formula for " + p.process_id);
        check(p.response_time == p.start_time - p.arrival_time, label + " RT formula for " + p.process_id);
        check(p.waiting_time >= 0 && p.response_time >= 0, label + " non-negative WT/RT for " + p.process_id);
        if (res.algorithm == AlgorithmType::SJF_NON_PREEMPTIVE) {
            check(p.preemptions == 0, label + " SJF has 0 preemptions for " + p.process_id);
        }
    }
}

fs::path resolveInputDir() {
    if (fs::exists("input/sample_input.csv")) {
        return fs::path("input");
    }
    if (fs::exists("../input/sample_input.csv")) {
        return fs::path("../input");
    }
    return fs::path("input");
}

void testSampleInputOracle(const fs::path& input_dir) {
    std::vector<Process> procs;
    std::string err;
    check(CsvHandler::loadProcesses((input_dir / "sample_input.csv").string(), procs, err),
          "Load sample_input.csv: " + err);
    if (procs.size() != 4) {
        return;
    }

    const SimulationResult sjf = Scheduler::runSJF(procs);
    verifyInvariants(sjf, "sample_input SJF");
    check(sjf.summary.total_context_switches == 4, "sample SJF CS == 4");
    check(sjf.summary.total_preemptions == 0, "sample SJF preemptions == 0");
    checkNear(sjf.summary.avg_waiting_time, 7.75, "sample SJF avg WT");
    checkNear(sjf.summary.avg_turnaround_time, 14.25, "sample SJF avg TAT");
    check(findProcess(sjf, "P1")->completion_time == 8, "sample SJF P1 comp == 8");
    check(findProcess(sjf, "P2")->completion_time == 12, "sample SJF P2 comp == 12");
    check(findProcess(sjf, "P4")->completion_time == 17, "sample SJF P4 comp == 17");
    check(findProcess(sjf, "P3")->completion_time == 26, "sample SJF P3 comp == 26");

    const SimulationResult srtf = Scheduler::runSRTF(procs);
    verifyInvariants(srtf, "sample_input SRTF");
    check(srtf.summary.total_context_switches == 5, "sample SRTF CS == 5");
    check(srtf.summary.total_preemptions == 1, "sample SRTF preemptions == 1");
    checkNear(srtf.summary.avg_waiting_time, 6.50, "sample SRTF avg WT");
    checkNear(srtf.summary.avg_turnaround_time, 13.00, "sample SRTF avg TAT");
    checkNear(srtf.summary.avg_response_time, 4.25, "sample SRTF avg RT");
    check(findProcess(srtf, "P1")->completion_time == 17 && findProcess(srtf, "P1")->preemptions == 1,
          "sample SRTF P1 comp == 17, preempt == 1");
    check(findProcess(srtf, "P2")->completion_time == 5, "sample SRTF P2 comp == 5");
    check(findProcess(srtf, "P4")->completion_time == 10, "sample SRTF P4 comp == 10");
    check(findProcess(srtf, "P3")->completion_time == 26, "sample SRTF P3 comp == 26");
}

void testNormalCaseOracle(const fs::path& input_dir) {
    std::vector<Process> procs;
    std::string err;
    check(CsvHandler::loadProcesses((input_dir / "normal.csv").string(), procs, err),
          "Load normal.csv: " + err);
    if (procs.size() != 5) {
        return;
    }

    const SimulationResult sjf = Scheduler::runSJF(procs);
    verifyInvariants(sjf, "normal SJF");
    check(sjf.summary.total_context_switches == 5, "normal SJF CS == 5");
    check(findProcess(sjf, "P1")->completion_time == 7, "normal SJF P1 comp == 7");
    check(findProcess(sjf, "P3")->completion_time == 8, "normal SJF P3 comp == 8");
    check(findProcess(sjf, "P5")->completion_time == 10, "normal SJF P5 comp == 10");
    check(findProcess(sjf, "P2")->completion_time == 14, "normal SJF P2 comp == 14");
    check(findProcess(sjf, "P4")->completion_time == 18, "normal SJF P4 comp == 18");

    const SimulationResult srtf = Scheduler::runSRTF(procs);
    verifyInvariants(srtf, "normal SRTF");
    check(srtf.summary.total_context_switches == 7, "normal SRTF CS == 7");
    check(srtf.summary.total_preemptions == 2, "normal SRTF preemptions == 2");
    check(findProcess(srtf, "P3")->completion_time == 5, "normal SRTF P3 comp == 5");
    check(findProcess(srtf, "P2")->completion_time == 7 && findProcess(srtf, "P2")->preemptions == 1,
          "normal SRTF P2 comp == 7, preempt == 1");
    check(findProcess(srtf, "P5")->completion_time == 9, "normal SRTF P5 comp == 9");
    check(findProcess(srtf, "P4")->completion_time == 13, "normal SRTF P4 comp == 13");
    check(findProcess(srtf, "P1")->completion_time == 18 && findProcess(srtf, "P1")->preemptions == 1,
          "normal SRTF P1 comp == 18, preempt == 1");
}

void testSameArrivalOracle(const fs::path& input_dir) {
    std::vector<Process> procs;
    std::string err;
    check(CsvHandler::loadProcesses((input_dir / "same_arrival.csv").string(), procs, err),
          "Load same_arrival.csv: " + err);
    if (procs.size() != 5) {
        return;
    }

    const SimulationResult sjf = Scheduler::runSJF(procs);
    const SimulationResult srtf = Scheduler::runSRTF(procs);
    verifyInvariants(sjf, "same_arrival SJF");
    verifyInvariants(srtf, "same_arrival SRTF");

    check(sjf.summary.total_context_switches == 5 && srtf.summary.total_context_switches == 5,
          "same_arrival CS == 5 for both");
    check(srtf.summary.total_preemptions == 0, "same_arrival SRTF preemptions == 0");
    checkNear(sjf.summary.avg_waiting_time, srtf.summary.avg_waiting_time,
              "same_arrival SJF == SRTF avg WT");
    check(findProcess(sjf, "P2")->completion_time == 2, "same_arrival P2 comp == 2");
    check(findProcess(sjf, "P4")->completion_time == 5, "same_arrival P4 comp == 5");
    check(findProcess(sjf, "P5")->completion_time == 9, "same_arrival P5 comp == 9");
    check(findProcess(sjf, "P1")->completion_time == 15, "same_arrival P1 comp == 15");
    check(findProcess(sjf, "P3")->completion_time == 23, "same_arrival P3 comp == 23");
}

void testTieCaseOracle(const fs::path& input_dir) {
    std::vector<Process> procs;
    std::string err;
    check(CsvHandler::loadProcesses((input_dir / "tie_case.csv").string(), procs, err),
          "Load tie_case.csv: " + err);
    if (procs.size() != 6) {
        return;
    }

    const SimulationResult sjf = Scheduler::runSJF(procs);
    const SimulationResult srtf = Scheduler::runSRTF(procs);
    verifyInvariants(sjf, "tie_case SJF");
    verifyInvariants(srtf, "tie_case SRTF");

    // Do dieu kien trung dung la < nghiem ngat, P1 khong bi ngat khi P2, P4, P5 den
    check(srtf.summary.total_preemptions == 0, "tie_case SRTF preemptions == 0");
    check(srtf.summary.total_context_switches == 6, "tie_case SRTF CS == 6");

    for (const auto& pid : {"P1", "P5", "P6", "P2", "P4", "P3"}) {
        check(findProcess(sjf, pid)->completion_time == findProcess(srtf, pid)->completion_time,
              std::string("tie_case SJF == SRTF for ") + pid);
    }
    check(findProcess(srtf, "P1")->completion_time == 4, "tie_case P1 (P1 < P3) comp == 4");
    check(findProcess(srtf, "P5")->completion_time == 6, "tie_case P5 (arr=2 < arr=4) comp == 6");
    check(findProcess(srtf, "P6")->completion_time == 8, "tie_case P6 comp == 8");
    check(findProcess(srtf, "P2")->completion_time == 11, "tie_case P2 (P2 < P4) comp == 11");
    check(findProcess(srtf, "P4")->completion_time == 14, "tie_case P4 comp == 14");
    check(findProcess(srtf, "P3")->completion_time == 18, "tie_case P3 comp == 18");
}

void testIdleCaseOracle(const fs::path& input_dir) {
    std::vector<Process> procs;
    std::string err;
    check(CsvHandler::loadProcesses((input_dir / "idle_case.csv").string(), procs, err),
          "Load idle_case.csv: " + err);
    if (procs.size() != 4) {
        return;
    }

    const SimulationResult sjf = Scheduler::runSJF(procs);
    verifyInvariants(sjf, "idle_case SJF");
    check(sjf.summary.total_time == 24, "idle_case SJF total_time == 24");
    checkNear(sjf.summary.cpu_utilization, 14.0 / 24.0 * 100.0, "idle_case SJF CPU util", 1e-4);

    const SimulationResult srtf = Scheduler::runSRTF(procs);
    verifyInvariants(srtf, "idle_case SRTF");
    check(srtf.summary.total_time == 24, "idle_case SRTF total_time == 24");
    check(srtf.summary.total_preemptions == 1, "idle_case SRTF preemptions == 1");
    check(findProcess(srtf, "P3")->completion_time == 14, "idle_case SRTF P3 comp == 14");
    check(findProcess(srtf, "P2")->completion_time == 17, "idle_case SRTF P2 comp == 17");
    check(findProcess(srtf, "P4")->completion_time == 24, "idle_case SRTF P4 comp == 24");
}

void testPreemptionCaseOracle(const fs::path& input_dir) {
    std::vector<Process> procs;
    std::string err;
    check(CsvHandler::loadProcesses((input_dir / "preemption_case.csv").string(), procs, err),
          "Load preemption_case.csv: " + err);
    if (procs.size() != 5) {
        return;
    }

    const SimulationResult srtf = Scheduler::runSRTF(procs);
    verifyInvariants(srtf, "preemption_case SRTF");
    check(srtf.summary.total_preemptions == 3, "preemption_case SRTF preemptions == 3");
    check(srtf.summary.total_context_switches == 8, "preemption_case SRTF CS == 8");
    check(findProcess(srtf, "P4")->completion_time == 4, "preemption_case SRTF P4 comp == 4");
    check(findProcess(srtf, "P3")->completion_time == 6 && findProcess(srtf, "P3")->preemptions == 1,
          "preemption_case SRTF P3 comp == 6");
    check(findProcess(srtf, "P5")->completion_time == 8, "preemption_case SRTF P5 comp == 8");
    check(findProcess(srtf, "P2")->completion_time == 13 && findProcess(srtf, "P2")->preemptions == 1,
          "preemption_case SRTF P2 comp == 13");
    check(findProcess(srtf, "P1")->completion_time == 22 && findProcess(srtf, "P1")->preemptions == 1,
          "preemption_case SRTF P1 comp == 22");
}

void testCsvValidation() {
    const fs::path tmp_dir = fs::path("build") / "tmp_csv_tests";
    fs::create_directories(tmp_dir);

    auto runInvalid = [&](const std::string& name, const std::string& content) {
        const fs::path p = tmp_dir / name;
        {
            std::ofstream ofs(p);
            ofs << content;
        }
        std::vector<Process> procs;
        std::string err;
        const bool ok = CsvHandler::loadProcesses(p.string(), procs, err);
        check(!ok && !err.empty(), "Reject invalid CSV (" + name + "): " + err);
    };

    std::vector<Process> missing_procs;
    std::string missing_err;
    check(!CsvHandler::loadProcesses((tmp_dir / "does_not_exist.csv").string(), missing_procs, missing_err),
          "Reject missing file");

    runInvalid("empty.csv", "");
    runInvalid("header_only.csv", "process_id,arrival_time,burst_time\n");
    runInvalid("bad_header.csv", "pid,arrival,burst\nP1,0,5\n");
    runInvalid("missing_col.csv", "process_id,arrival_time,burst_time\nP1,0\n");
    runInvalid("dup_id.csv", "process_id,arrival_time,burst_time\nP1,0,5\nP1,2,3\n");
    runInvalid("neg_arrival.csv", "process_id,arrival_time,burst_time\nP1,-1,5\n");
    runInvalid("zero_burst.csv", "process_id,arrival_time,burst_time\nP1,0,0\n");
    runInvalid("bad_number.csv", "process_id,arrival_time,burst_time\nP1,0,5abc\n");

    // Kiem tra UTF-8 BOM hop le
    {
        const fs::path bom_file = tmp_dir / "bom_valid.csv";
        {
            std::ofstream ofs(bom_file, std::ios::binary);
            const unsigned char bom[] = {0xEF, 0xBB, 0xBF};
            ofs.write(reinterpret_cast<const char*>(bom), 3);
            ofs << "process_id,arrival_time,burst_time\nP1,0,4\n";
        }
        std::vector<Process> procs;
        std::string err;
        check(CsvHandler::loadProcesses(bom_file.string(), procs, err) && procs.size() == 1,
              "Accept valid UTF-8 BOM CSV: " + err);
    }

    fs::remove_all(tmp_dir);
}

void exportSampleOutputs(const fs::path& input_dir) {
    fs::path out_dir = (input_dir == fs::path("../input")) ? fs::path("../output") : fs::path("output");
    if (!fs::exists(out_dir)) {
        return;
    }

    std::vector<Process> procs;
    std::string err;
    if (!CsvHandler::loadProcesses((input_dir / "sample_input.csv").string(), procs, err)) {
        check(false, "Export sample load failed: " + err);
        return;
    }

    const SimulationResult sjf = Scheduler::runSJF(procs, true);
    const SimulationResult srtf = Scheduler::runSRTF(procs, true);

    check(CsvHandler::writeMetrics((out_dir / "result_metrics.csv").string(), {sjf, srtf}, err),
          "Write output/result_metrics.csv: " + err);
    check(CsvHandler::writeTrace((out_dir / "execution_trace.csv").string(), srtf, err),
          "Write output/execution_trace.csv: " + err);
}

void runBenchmarks(const fs::path& input_dir) {
    std::cout << "\n--- Benchmark hieu nang (std::chrono, record_trace = false) ---\n";

    // 1. Stress 10k tu file CSV
    {
        std::vector<Process> procs;
        std::string err;
        check(CsvHandler::loadProcesses((input_dir / "stress_10k.csv").string(), procs, err),
              "Load stress_10k.csv: " + err);
        if (procs.size() == 10000) {
            const SimulationResult sjf = Scheduler::runSJF(procs, false);
            const SimulationResult srtf = Scheduler::runSRTF(procs, false);
            verifyInvariants(sjf, "stress_10k SJF");
            verifyInvariants(srtf, "stress_10k SRTF");
            std::cout << std::fixed << std::setprecision(3)
                      << "N = 10,000 (CSV) | SJF: " << sjf.summary.execution_time_ms << " ms"
                      << " | SRTF: " << srtf.summary.execution_time_ms << " ms"
                      << " (preemptions=" << srtf.summary.total_preemptions << ")\n";
        }
    }

    // 2. Stress N = 1,000 va N = 50,000 sinh tu dong
    std::mt19937 rng(2026);
    for (int n : {1000, 50000}) {
        std::vector<Process> procs;
        procs.reserve(static_cast<std::size_t>(n));
        std::uniform_int_distribution<long long> arr_dist(0, n / 2);
        std::uniform_int_distribution<long long> burst_dist(1, 50);

        for (int i = 1; i <= n; ++i) {
            Process p;
            p.process_id = "P" + std::to_string(i);
            p.arrival_time = arr_dist(rng);
            p.burst_time = burst_dist(rng);
            procs.push_back(std::move(p));
        }

        const SimulationResult sjf = Scheduler::runSJF(procs, false);
        const SimulationResult srtf = Scheduler::runSRTF(procs, false);
        verifyInvariants(sjf, "synthetic_" + std::to_string(n) + " SJF");
        verifyInvariants(srtf, "synthetic_" + std::to_string(n) + " SRTF");
        std::cout << std::fixed << std::setprecision(3)
                  << "N = " << n << " (gen) | SJF: " << sjf.summary.execution_time_ms << " ms"
                  << " | SRTF: " << srtf.summary.execution_time_ms << " ms"
                  << " (preemptions=" << srtf.summary.total_preemptions << ")\n";
    }
}

} // namespace

int main() {
    const fs::path input_dir = resolveInputDir();

    testSampleInputOracle(input_dir);
    testNormalCaseOracle(input_dir);
    testSameArrivalOracle(input_dir);
    testTieCaseOracle(input_dir);
    testIdleCaseOracle(input_dir);
    testPreemptionCaseOracle(input_dir);
    testCsvValidation();
    exportSampleOutputs(input_dir);
    runBenchmarks(input_dir);

    std::cout << "\n========================================\n";
    if (g_failures == 0) {
        std::cout << "[PASS] Tat ca Unit Test Oracle, CSV Validation & Benchmark deu dat!\n";
        return 0;
    }
    std::cerr << "[FAIL] Co " << g_failures << " kiem tra that bai.\n";
    return 1;
}
