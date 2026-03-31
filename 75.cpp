#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

using namespace std;

vector<int> clients;
mutex clients_mutex;

void handle_client(int client_socket) {
    char buffer[1024];
    
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytes_received = recv(client_socket, buffer, sizeof(buffer), 0);
        
        if (bytes_received <= 0) {
            // Remove client from list
            lock_guard<mutex> guard(clients_mutex);
            auto it = find(clients.begin(), clients.end(), client_socket);
            if (it != clients.end()) {
                clients.erase(it);
            }
            close(client_socket);
            cout << "Client disconnected. Total clients: " << clients.size() << endl;
            return;
        }

        // Broadcast message to all other clients
        {
            lock_guard<mutex> guard(clients_mutex);
            for (int other : clients) {
                if (other != client_socket) {
                    send(other, buffer, bytes_received, 0);
                }
            }
        }
    }
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        cerr << "Failed to create socket" << endl;
        return 1;
    }

    sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(8080);

    if (bind(server_fd, (sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        cerr << "Bind failed" << endl;
        return 1;
    }

    if (listen(server_fd, 5) == -1) {
        cerr << "Listen failed" << endl;
        return 1;
    }

    cout << "Server listening on port 8080..." << endl;

    while (true) {
        sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_socket = accept(server_fd, (sockaddr*)&client_addr, &client_len);
        
        if (client_socket == -1) {
            cerr << "Accept failed" << endl;
            continue;
        }

        {
            lock_guard<mutex> guard(clients_mutex);
            clients.push_back(client_socket);
        }

        cout << "New client connected (" << inet_ntoa(client_addr.sin_addr) 
             << "). Total clients: " << clients.size() << endl;

        thread(handle_client, client_socket).detach();
    }

    close(server_fd);
    return 0;
}
#include <iostream>
#include <thread>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

using namespace std;

void receive_messages(int sock) {
    char buffer[1024];
    while (true) {
        int bytes = recv(sock, buffer, sizeof(buffer), 0);
        if (bytes <= 0) break;
        cout << string(buffer, bytes) << endl;
    }
}

int main() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);

    connect(sock, (sockaddr*)&server_addr, sizeof(server_addr));
    
    thread(receive_messages, sock).detach();
    
    string message;
    while (getline(cin, message)) {
        send(sock, message.c_str(), message.size(), 0);
    }
    
    close(sock);
    return 0;
}