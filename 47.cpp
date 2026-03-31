#include <iostream>
#include <fstream>
#include <string>
#include <cstdlib>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <chrono>
#include <iomanip>

using namespace std;
using namespace chrono;

class ServiceMonitor {
private:
    const string service_name;
    const string start_cmd;
    const string pid_file;
    const string log_file;
    const int check_interval;

    bool is_service_running(pid_t pid) {
        return kill(pid, 0) == 0;
    }

    pid_t read_pid() {
        ifstream pid_stream(pid_file);
        if (!pid_stream) return -1;
        
        pid_t pid;
        pid_stream >> pid;
        return pid_stream.fail() ? -1 : pid;
    }

    void log_event(const string& message) {
        ofstream log_stream(log_file, ios::app);
        auto now = system_clock::to_time_t(system_clock::now());
        log_stream << put_time(localtime(&now), "[%Y-%m-%d %H:%M:%S] ") 
                 << message << endl;
    }

    bool start_service() {
        pid_t pid = fork();
        if (pid == 0) {
            setsid();
            execl("/bin/sh", "sh", "-c", start_cmd.c_str(), (char*)nullptr);
            exit(EXIT_FAILURE);
        } else if (pid > 0) {
            int status;
            waitpid(pid, &status, 0);
            return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        }
        return false;
    }

public:
    ServiceMonitor(const string& name, const string& cmd, 
                  const string& pid_path, const string& log_path,
                  int interval = 60)
        : service_name(name), start_cmd(cmd), pid_file(pid_path),
          log_file(log_path), check_interval(interval) {}

    void run() {
        log_event("Service monitor started for: " + service_name);
        
        while (true) {
            pid_t pid = read_pid();
            
            if (pid == -1 || !is_service_running(pid)) {
                log_event("Service " + service_name + " is down. Restarting...");
                
                if (start_service()) {
                    log_event("Service restarted successfully");
                } else {
                    log_event("Failed to restart service");
                }
            }
            
            sleep(check_interval);
        }
    }
};
// Add graceful shutdown:
void setup_signal_handlers() {
    struct sigaction sa;
    sa.sa_handler = [](int) { /* handle shutdown */ };
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);
}
int main() {
    // Configuration
    const string SERVICE_NAME = "my_backend_service";
    const string START_CMD = "/usr/local/bin/my_service --daemon";
    const string PID_FILE = "/var/run/my_service.pid";
    const string LOG_FILE = "/var/log/service_monitor.log";

    ServiceMonitor monitor(SERVICE_NAME, START_CMD, PID_FILE, LOG_FILE);
    monitor.run();

    return 0;
}