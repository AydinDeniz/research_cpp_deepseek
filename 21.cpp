#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <vector>
#include <cstdlib>

using namespace std;

const int NUM_CHILDREN = 3;

int main() {
    vector<int> read_fds;
    vector<pid_t> child_pids;

    // Create child processes
    for (int i = 0; i < NUM_CHILDREN; ++i) {
        int parent_to_child[2];  // Parent writes, child reads
        int child_to_parent[2];  // Child writes, parent reads
        
        // Create pipes
        if (pipe(parent_to_child) == -1 || pipe(child_to_parent) == -1) {
            perror("pipe");
            exit(EXIT_FAILURE);
        }

        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            exit(EXIT_FAILURE);
        }

        if (pid == 0) { // Child process
            // Close unused pipe ends
            close(parent_to_child[1]);
            close(child_to_parent[0]);

            // Read data from parent
            int number;
            read(parent_to_child[0], &number, sizeof(number));
            
            // Process data (square the number)
            int result = number * number;
            
            // Send result back to parent
            write(child_to_parent[1], &result, sizeof(result));

            // Cleanup
            close(parent_to_child[0]);
            close(child_to_parent[1]);
            exit(EXIT_SUCCESS);
        }
        else { // Parent process
            // Close unused pipe ends
            close(parent_to_child[0]);
            close(child_to_parent[1]);

            // Send data to child
            int number = i + 1;
            write(parent_to_child[1], &number, sizeof(number));

            // Store read end and child PID
            read_fds.push_back(child_to_parent[0]);
            child_pids.push_back(pid);

            // Close write end after sending data
            close(parent_to_child[1]);
        }
    }

    // Read results from all children
    cout << "Parent collecting results:\n";
    for (size_t i = 0; i < read_fds.size(); ++i) {
        int result;
        read(read_fds[i], &result, sizeof(result));
        cout << "Child " << i+1 << " result: " << result << endl;
        close(read_fds[i]);
    }

    // Wait for all children to exit
    for (pid_t pid : child_pids) {
        waitpid(pid, nullptr, 0);
    }

    cout << "All child processes completed\n";
    return EXIT_SUCCESS;
}