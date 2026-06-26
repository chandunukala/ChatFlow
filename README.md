# ChatFlow 
> A multi-user terminal chat application built from scratch in C++ using raw POSIX sockets.

![Language](https://img.shields.io/badge/Language-C%2B%2B-blue)
![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20WSL-green)
![Phase](https://img.shields.io/badge/Status-Complete-brightgreen)

---

## What is ChatFlow?
ChatFlow is a fully functional TCP-based chat server and client built in C++ without any networking libraries — just raw POSIX sockets, threads, and OpenSSL.

Built as a deep-dive into systems programming concepts including socket programming, multithreading, mutex synchronization, and SHA256 file integrity verification.

---

## Features
- Multi-user chat room (multiple clients simultaneously)
- Username registration on connect
- Broadcast messaging to all connected clients
- Private messaging (`/msg username message`)
- File transfer with SHA256 integrity verification (`/send username filepath`)
- Timestamped messages (server-side clock)
- Persistent chat history saved to file
- Clean color-coded CLI interface

---

## Tech Stack
| Technology | Purpose |
|---|---|
| C++ (POSIX Sockets) | TCP server/client communication |
| `std::thread` / `std::mutex` | Concurrent client handling |
| OpenSSL (SHA256) | File chunk integrity verification |
| `std::map` | Username → socket mapping |
| ANSI Escape Codes | Terminal UI colors |

---

## Architecture
┌─────────────────────────────────────────────┐

│                  SERVER                      │

│                                             │

│  Main Thread → accepts new clients          │

│  ┌──────────┐ ┌──────────┐ ┌──────────┐    │

│  │ Thread 1 │ │ Thread 2 │ │ Thread 3 │    │

│  │ Client 1 │ │ Client 2 │ │ Client 3 │    │

│  └──────────┘ └──────────┘ └──────────┘    │

│         shared: std::map + std::mutex        │

└─────────────────────────────────────────────┘
┌─────────────────────────────────────────────┐

│                  CLIENT                      │

│  Main Thread → reads keyboard → sends        │

│  Receive Thread → receives → displays        │

└─────────────────────────────────────────────┘
---

## How to Run

### Prerequisites
```bash
sudo apt install g++ libssl-dev -y
```

### Compile
```bash
g++ server.cpp -o server -pthread -lssl -lcrypto
g++ client.cpp -o client -pthread -lssl -lcrypto
```

### Run
```bash
# Terminal 1 — start server
./server

# Terminal 2 — connect as first client
./client

# Terminal 3 — connect as second client
./client
```

---

## Usage

### Send a broadcast message
Hello everyone!
### Send a private message
/msg Ravi Hey this is private!

### Transfer a file
/send Ravi /home/sindhu/document.pdf

### Quit
/quit

---

## Project Structure
ChatFlow/

├── server.cpp        # TCP server — handles all clients

├── client.cpp        # TCP client — UI + sending

├── file_sender.h     # File chunking + SHA256 sending

├── file_receiver.h   # File receiving + SHA256 verification

└── README.md
---

## Key Concepts Learned
- **POSIX Socket API** — `socket()`, `bind()`, `listen()`, `accept()`, `connect()`
- **TCP three-way handshake** — how connections are established
- **Multithreading** — one thread per client, detached threads
- **Mutex synchronization** — protecting shared `std::map` with `std::lock_guard`
- **SHA256 hashing** — chunk integrity verification using OpenSSL
- **Binary file I/O** — chunked reading/writing with `ifstream`/`ofstream`
- **ANSI escape codes** — terminal color and cursor control

---

## Author
**Chandu Nukala** — Built as a systems programming deep dive project

