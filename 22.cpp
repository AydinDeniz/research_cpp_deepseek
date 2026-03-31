#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <dirent.h>
#include <unistd.h>
#include <sys/time.h>

using namespace std;

struct ProcessInfo {
    pid_t pid;
    string name;
    double cpu_usage;
    long memory;
    long total_time;
};

// Function to get current time in seconds
double get_current_time() {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return tv.tv_sec + tv.tv_usec / 1e6;
}

// Get list of all PIDs in the system
vector<pid_t> get_all_pids() {
    vector<pid_t> pids;
    DIR* dir = opendir("/proc");
    if (!dir) return pids;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_type == DT_DIR) {
            char* end;
            pid_t pid = strtol(entry->d_name, &end, 10);
            if (*end == '\0') pids.push_back(pid);
        }
    }
    closedir(dir);
    return pids;
}

// Read process information from /proc
bool read_process_info(pid_t pid, ProcessInfo& info) {
    string stat_path = "/proc/" + to_string(pid) + "/stat";
    ifstream stat_file(stat_path);
    if (!stat_file) return false;

    string line;
    getline(stat_file, line);
    
    size_t first_paren = line.find('(');
    size_t last_paren = line.rfind(')');
    if (first_paren == string::npos || last_paren == string::npos) return false;

    info.name = line.substr(first_paren + 1, last_paren - first_paren - 1);
    string rest = line.substr(last_paren + 2);

    istringstream iss(rest);
    vector<string> fields;
    string field;
    while (iss >> field) fields.push_back(field);

    if (fields.size() < 22) return false;

    long utime = stol(fields[11]);
    long stime = stol(fields[12]);
    info.total_time = utime + stime;

    // Read memory from status file
    string status_path = "/proc/" + to_string(pid) + "/status";
    ifstream status_file(status_path);
    while (status_file) {
        string status_line;
        getline(status_file, status_line);
        if (status_line.find("VmRSS:") == 0) {
            istringstream iss(status_line.substr(6));
            iss >> info.memory;
            info.memory *= 1024; // Convert kB to bytes
            break;
        }
    }

    return true;
}

int main() {
    unordered_map<pid_t, ProcessInfo> prev_processes;
    double prev_time = get_current_time();

    while (true) {
        sleep(10);
        double current_time = get_current_time();
        double elapsed = current_time - prev_time;
        prev_time = current_time;

        vector<pid_t> pids = get_all_pids();
        vector<ProcessInfo> current_processes;

        // Collect current process information
        for (pid_t pid : pids) {
            ProcessInfo info;
            info.pid = pid;
            if (!read_process_info(pid, info)) continue;

            auto it = prev_processes.find(pid);
            if (it != prev_processes.end()) {
                long time_diff = info.total_time - it->second.total_time;
                info.cpu_usage = (time_diff / sysconf(_SC_CLK_TCK)) / elapsed * 100.0;
            } else {
                info.cpu_usage = 0.0;
            }

            current_processes.push_back(info);
        }

        // Update previous process map
        prev_processes.clear();
        for (const auto& info : current_processes) {
            prev_processes[info.pid] = info;
        }

        // Sort by CPU and memory
        sort(current_processes.begin(), current_processes.end(),
            [](const ProcessInfo& a, const ProcessInfo& b) {
                if (a.cpu_usage != b.cpu_usage)
                    return a.cpu_usage > b.cpu_usage;
                return a.memory > b.memory;
            });

        // Print top 5
        cout << "\nTop 5 Processes (CPU% / Memory):\n";
        cout << "PID\tCPU%\tMEMORY\tNAME\n";
        for (int i = 0; i < 5 && i < current_processes.size(); ++i) {
            const auto& p = current_processes[i];
            cout << p.pid << "\t"
                 << fixed << setprecision(1) << p.cpu_usage << "%\t"
                 << p.memory / 1024 / 1024 << "MB\t"
                 << p.name.substr(0, 20) << "\n";
        }
    }

    return 0;
}