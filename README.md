# ⚡ Smart Stealth Port Scanner

A high-performance, asynchronous TCP port scanner and network reconnaissance engine developed from scratch in modern **C++17**. The tool utilizes custom low-level socket programming, a custom task-queue-based Thread Pool architecture, and Non-blocking I/O to achieve rapid, resource-efficient port discovery across large networks.

---

## 🎯 Overview & Motivation

Traditional multi-threaded network scanners often spawn a new OS-level thread for every single target port. This naive approach leads to massive CPU overhead, thread-context switching delays, and socket descriptor exhaustion when scanning large ranges (e.g., all 65,535 ports).

**Smart Stealth Port Scanner** solves this fundamental engineering challenge by implementing a dedicated **Fixed-Worker Thread Pool**:
1. Worker threads are spawned once at startup based on hardware concurrency.
2. Port scanning tasks are dispatched into a synchronized, thread-safe job queue.
3. Threads pull jobs asynchronously and perform non-blocking socket connections with millisecond-level timeout controls.

---

## 🏗️ Architecture & Core Components

### 1. Custom Thread Pool Pattern
- Built with `std::thread`, `std::mutex`, and `std::condition_variable`.
- Prevents resource exhaustion by queuing connection tasks and dynamically load-balancing them across available CPU cores.
- Uses `std::future` and `std::promise` abstractions to capture asynchronous scan results and response times cleanly without race conditions.

### 2. Low-Level Non-Blocking Sockets
- Operates at the transport layer using raw socket descriptors.
- Configures non-blocking socket I/O (`ioctlsocket` / `fcntl` / `select`) to eliminate blocking connection bottlenecks.
- Granular timeout handling ensures closed, dead, or filtered ports do not stall worker threads.

### 3. Memory Safety & RAII Principles
- Employs strict Resource Acquisition Is Initialization (RAII) wrappers around network socket lifecycles.
- Automatically guarantees clean socket teardown (`closesocket` / `close`) even during abrupt timeouts or exceptions, preventing descriptor leaks.

### 4. Cross-Platform Abstraction Layer
- Employs preprocessor conditional directives to abstract operating system networking differences:
  - **Windows:** Native `Winsock2` API (`ws2_32.lib`).
  - **Linux / POSIX:** Native `<sys/socket.h>`, `<arpa/inet.h>`, and `<fcntl.h>`.

---

## 🛠️ Technical Specifications

| Component | Technology / Standard |
| :--- | :--- |
| **Language Standard** | C++17 |
| **Concurrency Model** | Worker Thread Pool, Task Queue, Mutex Locks |
| **Networking APIs** | Winsock2 (Windows) / POSIX Sockets (Linux) |
| **Memory Management** | RAII, Zero Raw Dynamic Allocations |
| **I/O Strategy** | Non-blocking Asynchronous Socket Poll |

---

## 🚀 Building & Running

### Linux / WSL / macOS
```bash
# Compile using G++
g++ -std=c++17 main.cpp -lpthread -o scanner

# Run the scanner against localhost
./scanner 127.0.0.1
```

### Windows (MinGW-w64 / MSYS2)
```powershell
# Compile linking against Windows Sockets library
g++ -std=c++17 main.cpp -lws2_32 -o scanner.exe

# Run the scanner
.\scanner.exe 127.0.0.1
```

---

## 📊 Sample Output Format

```text
[+] Target: 127.0.0.1
[+] Active Worker Threads: 8
[+] Scanning ports [1 - 1024]...

[OPEN] Port 80   (HTTP)    - Response Time: 1.42 ms
[OPEN] Port 443  (HTTPS)   - Response Time: 1.18 ms
[OPEN] Port 3306 (MySQL)   - Response Time: 2.05 ms

--------------------------------------------------
[✓] Scan completed in 1.84 seconds. 3 open ports found.
```

---

## ⚠️ Disclaimer
*This project is strictly created for academic, educational, and authorized network penetration testing purposes. Scanning targets without prior mutual consent is illegal.*
