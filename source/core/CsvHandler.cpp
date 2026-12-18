#include "CsvHandler.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace os_sch {

namespace {

std::string trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string toLower(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

void stripUtf8Bom(std::string& s) {
    if (s.size() >= 3 &&
        static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB &&
        static_cast<unsigned char>(s[2]) == 0xBF) {
        s.erase(0, 3);
    }
}

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> cols;
    std::size_t start = 0;
    while (true) {
        const std::size_t pos = line.find(',', start);
        if (pos == std::string::npos) {
            cols.push_back(trim(line.substr(start)));
            break;
        }
        cols.push_back(trim(line.substr(start, pos - start)));
        start = pos + 1;
    }
    return cols;
}

bool parseStrictLongLong(const std::string& raw, long long& out_val) {
    const std::string s = trim(raw);
    if (s.empty()) {
        return false;
    }
    try {
        std::size_t pos = 0;
        const long long val = std::stoll(s, &pos, 10);
        if (pos != s.size()) {
            return false;
        }
        out_val = val;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

std::string joinReadyQueue(const std::vector<std::string>& ready_queue) {
    if (ready_queue.empty()) {
        return "-";
    }
    std::ostringstream oss;
    for (std::size_t i = 0; i < ready_queue.size(); ++i) {
        if (i > 0) {
            oss << '|';
        }
        oss << ready_queue[i];
    }
    return oss.str();
}

} // namespace

bool CsvHandler::loadProcesses(const std::string& file_path,
                               std::vector<Process>& out_processes,
                               std::string& out_error) {
    out_processes.clear();
    out_error.clear();

    std::ifstream ifs(file_path);
    if (!ifs.is_open()) {
        out_error = "Khong the mo file CSV: " + file_path;
        return false;
    }

    std::string line;
    std::size_t line_no = 0;
    bool header_found = false;

    while (std::getline(ifs, line)) {
        ++line_no;
        if (line_no == 1) {
            stripUtf8Bom(line);
        }
        if (trim(line).empty()) {
            continue;
        }

        const std::vector<std::string> cols = splitCsvLine(line);
        if (cols.size() != 3) {
            out_error = "Loi dinh dang tai dong " + std::to_string(line_no) +
                        ": yeu cau dung 3 cot (process_id,arrival_time,burst_time), tim thay " +
                        std::to_string(cols.size()) + " cot.";
            out_processes.clear();
            return false;
        }

        if (toLower(cols[0]) != "process_id" ||
            toLower(cols[1]) != "arrival_time" ||
            toLower(cols[2]) != "burst_time") {
            out_error = "Header CSV khong hop le tai dong " + std::to_string(line_no) +
                        ": yeu cau 'process_id,arrival_time,burst_time'.";
            out_processes.clear();
            return false;
        }

        header_found = true;
        break;
    }

    if (!header_found) {
        out_error = "File CSV rong: " + file_path;
        return false;
    }

    std::unordered_set<std::string> seen_ids;

    while (std::getline(ifs, line)) {
        ++line_no;
        if (trim(line).empty()) {
            continue;
        }

        const std::vector<std::string> cols = splitCsvLine(line);
        if (cols.size() != 3) {
            out_error = "Thieu hoac du cot tai dong " + std::to_string(line_no) +
                        ": yeu cau 3 cot (process_id,arrival_time,burst_time), tim thay " +
                        std::to_string(cols.size()) + " cot.";
            out_processes.clear();
            return false;
        }

        const std::string& pid = cols[0];
        if (pid.empty()) {
            out_error = "process_id rong tai dong " + std::to_string(line_no) + ".";
            out_processes.clear();
            return false;
        }

        if (!seen_ids.insert(pid).second) {
            out_error = "Trung process_id '" + pid + "' tai dong " + std::to_string(line_no) + ".";
            out_processes.clear();
            return false;
        }

        long long arrival_time = 0;
        if (!parseStrictLongLong(cols[1], arrival_time) || arrival_time < 0) {
            out_error = "arrival_time khong hop le tai dong " + std::to_string(line_no) +
                        " ('" + cols[1] + "'): phai la so nguyen >= 0.";
            out_processes.clear();
            return false;
        }

        long long burst_time = 0;
        if (!parseStrictLongLong(cols[2], burst_time) || burst_time <= 0) {
            out_error = "burst_time khong hop le tai dong " + std::to_string(line_no) +
                        " ('" + cols[2] + "'): phai la so nguyen > 0.";
            out_processes.clear();
            return false;
        }

        Process p;
        p.process_id = pid;
        p.arrival_time = arrival_time;
        p.burst_time = burst_time;
        p.remaining_time = burst_time;
        out_processes.push_back(std::move(p));
    }

    if (out_processes.empty()) {
        out_error = "File CSV chi co header, khong co du lieu tien trinh nao.";
        return false;
    }

    return true;
}

bool CsvHandler::writeMetrics(const std::string& file_path,
                              const std::vector<SimulationResult>& results,
                              std::string& out_error) {
    out_error.clear();
    std::ofstream ofs(file_path);
    if (!ofs.is_open()) {
        out_error = "Khong the tao hoac ghi file metrics: " + file_path;
        return false;
    }

    ofs << "algorithm,process_id,arrival_time,burst_time,start_time,completion_time,"
           "turnaround_time,waiting_time,response_time,preemptions\n";

    for (const auto& res : results) {
        const std::string algo_name = toString(res.algorithm);
        for (const auto& p : res.processes) {
            ofs << algo_name << ','
                << p.process_id << ','
                << p.arrival_time << ','
                << p.burst_time << ','
                << p.start_time << ','
                << p.completion_time << ','
                << p.turnaround_time << ','
                << p.waiting_time << ','
                << p.response_time << ','
                << p.preemptions << '\n';
        }
    }

    if (!ofs.good()) {
        out_error = "Loi khi ghi du lieu ra file metrics: " + file_path;
        return false;
    }
    return true;
}

bool CsvHandler::writeTrace(const std::string& file_path,
                            const SimulationResult& result,
                            std::string& out_error) {
    out_error.clear();
    std::ofstream ofs(file_path);
    if (!ofs.is_open()) {
        out_error = "Khong the tao hoac ghi file trace: " + file_path;
        return false;
    }

    ofs << "time,event_type,running_pid,remaining_time,ready_queue,context_switches\n";

    for (const auto& ev : result.trace) {
        ofs << ev.time << ','
            << toString(ev.event_type) << ','
            << ev.running_pid << ','
            << ev.remaining_time << ','
            << joinReadyQueue(ev.ready_queue) << ','
            << ev.context_switches << '\n';
    }

    if (!ofs.good()) {
        out_error = "Loi khi ghi du lieu ra file trace: " + file_path;
        return false;
    }
    return true;
}

} // namespace os_sch
