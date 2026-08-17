#include <iostream>
#include <vector>
#include <string>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <atomic>
#include <algorithm>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef SOCKET socket_t;
    #define CLOSE_SOCKET(s) closesocket(s)
    #define IS_INVALID_SOCKET(s) ((s) == INVALID_SOCKET)
#else
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    typedef int socket_t;
    #define CLOSE_SOCKET(s) close(s)
    #define IS_INVALID_SOCKET(s) ((s) < 0)
#endif

// RAII Wrapper for Network Environment initialization (Windows Winsock)
class NetworkEnvironment {
public:
    NetworkEnvironment() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "[-] Winsock initialization failed." << std::endl;
        }
#endif
    }
    ~NetworkEnvironment() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
};

// Thread-Safe Job Queue & Worker Pool
class ThreadPool {
public:
    ThreadPool(size_t threads) : stop(false) {
        for (size_t i = 0; i < threads; ++i) {
            workers.emplace_back([this]() {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(this->queue_mutex);
                        this->condition.wait(lock, [this]() {
                            return this->stop || !this->tasks.empty();
                        });
                        if (this->stop && this->tasks.empty()) {
                            return;
                        }
                        task = std::move(this->tasks.front());
                        this->tasks.pop();
                    }
                    task();
                }
            });
        }
    }

    template<class F>
    void enqueue(F&& f) {
        {
            std::unique_lock<std::mutex> lock(queue_mutex);
            tasks.emplace(std::forward<F>(f));
        }
        condition.notify_one();
    }

    ~ThreadPool() {
        {
            std::unique_lock<std::mutex> lock(queue_mutex);
            stop = true;
        }
        condition.notify_all();
        for (std::thread &worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex queue_mutex;
    std::condition_variable condition;
    bool stop;
};

// Asynchronous Non-blocking TCP Port Scan
bool scan_port(const std::string& ip, int port, int timeout_ms, double& response_time) {
    socket_t sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (IS_INVALID_SOCKET(sock)) return false;

    // Set Non-blocking mode
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(sock, FIONBIO, &mode);
#else
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif

    sockaddr_in target;
    target.sin_family = AF_INET;
    target.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &target.sin_addr);

    auto start_time = std::chrono::high_resolution_clock::now();
    connect(sock, (sockaddr*)&target, sizeof(target));

    fd_set fdset;
    FD_ZERO(&fdset);
    FD_SET(sock, &fdset);

    timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    bool is_open = false;
    if (select(static_cast<int>(sock + 1), nullptr, &fdset, nullptr, &tv) == 1) {
        int so_error;
        socklen_t len = sizeof(so_error);
        getsockopt(sock, SOL_SOCKET, SO_ERROR, (char*)&so_error, &len);
        if (so_error == 0) {
            is_open = true;
            auto end_time = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> elapsed = end_time - start_time;
            response_time = elapsed.count();
        }
    }

    CLOSE_SOCKET(sock);
    return is_open;
}

int main(int argc, char* argv[]) {
    NetworkEnvironment net_env;

    std::string target_ip = (argc > 1) ? argv[1] : "127.0.0.1";
    int start_port = 1;
    int end_port = 1024;
    int timeout_ms = 400;

    unsigned int num_threads = std::thread::hardware_concurrency();
    if (num_threads == 0) num_threads = 8;

    std::cout << "[+] Target: " << target_ip << std::endl;
    std::cout << "[+] Active Worker Threads: " << num_threads << std::endl;
    std::cout << "[+] Scanning ports [" << start_port << " - " << end_port << "]..." << std::endl;
    std::cout << "--------------------------------------------------" << std::endl;

    std::mutex print_mutex;
    std::atomic<int> open_ports_count(0);
    auto total_start = std::chrono::high_resolution_clock::now();

    {
        ThreadPool pool(num_threads);
        for (int port = start_port; port <= end_port; ++port) {
            pool.enqueue([&, port]() {
                double response_time = 0.0;
                if (scan_port(target_ip, port, timeout_ms, response_time)) {
                    open_ports_count++;
                    std::lock_guard<std::mutex> lock(print_mutex);
                    std::cout << "[OPEN] Port " << port 
                              << "\t- Response Time: " << response_time << " ms" << std::endl;
                }
            });
        }
    } // ThreadPool destructor waits for all tasks to complete

    auto total_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> total_duration = total_end - total_start;

    std::cout << "--------------------------------------------------" << std::endl;
    std::cout << "[✓] Scan completed in " << total_duration.count() 
              << " seconds. " << open_ports_count.load() << " open ports found." << std::endl;

    return 0;
}
