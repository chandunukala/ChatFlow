#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <thread>
#include <string>
#include <sstream>
#include <vector>
#include <mutex>
#include "file_sender.h"
#include "file_receiver.h"

// ─────────────────────────────────────────
// ANSI Color codes
// ─────────────────────────────────────────
#define RESET   "\033[0m"
#define BOLD    "\033[1m"
#define GREEN   "\033[32m"
#define CYAN    "\033[36m"
#define YELLOW  "\033[33m"
#define RED     "\033[31m"
#define WHITE   "\033[37m"
#define BLUE    "\033[34m"

// ─────────────────────────────────────────
// Stores all messages to redisplay on screen
// ─────────────────────────────────────────
std::vector<std::string> messageHistory;
std::mutex historyMutex;
std::string currentInput = "";  // what user is currently typing

// ─────────────────────────────────────────
// Print the ChatFlow header
// ─────────────────────────────────────────
void printHeader() {
    std::cout << BOLD << CYAN;
    std::cout << "╔════════════════════════════════════════╗\n";
    std::cout << "║           ChatFlow v1.0                ║\n";
    std::cout << "║   C++ Socket Chat — Phase 5            ║\n";
    std::cout << "╚════════════════════════════════════════╝\n";
    std::cout << RESET;
}

// ─────────────────────────────────────────
// Redraws the entire screen
// Called every time a new message arrives
// ─────────────────────────────────────────
void redrawScreen() {
    // Clear screen
    std::cout << "\033[2J\033[H";

    // Print header
    printHeader();

    // Print all messages
    {
        std::lock_guard<std::mutex> lock(historyMutex);
        for (const auto& msg : messageHistory) {
            std::cout << msg << "\n";
        }
    }

    // Divider line
    std::cout << CYAN << "────────────────────────────────────────\n" << RESET;

    // Input prompt — always at bottom
    std::cout << BOLD << GREEN << "You: " << RESET << currentInput;
    std::cout.flush();
}

// ─────────────────────────────────────────
// Format incoming messages with color
// ─────────────────────────────────────────
std::string formatMessage(const std::string& raw) {
    // Private message → yellow
    if (raw.find("[Private") != std::string::npos) {
        return YELLOW + raw + RESET;
    }
    // Server message → cyan
    if (raw.find("[Server]") != std::string::npos) {
        return CYAN + raw + RESET;
    }
    // Regular message → white
    return WHITE + raw + RESET;
}

// ─────────────────────────────────────────
// Receive thread — handles incoming messages
// ─────────────────────────────────────────
void receiveMessages(int clientSocket) {
    char buffer[1024];
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesReceived <= 0) {
            std::lock_guard<std::mutex> lock(historyMutex);
            messageHistory.push_back(RED + std::string("[Disconnected from server]") + RESET);
            redrawScreen();
            break;
        }

        std::string message(buffer, bytesReceived);

        // Handle incoming file
        if (message == "FILE_INCOMING") {
            {
                std::lock_guard<std::mutex> lock(historyMutex);
                messageHistory.push_back(YELLOW + std::string("[Incoming file! Receiving...]") + RESET);
            }
            redrawScreen();
            receiveFile(clientSocket, ".");
            {
                std::lock_guard<std::mutex> lock(historyMutex);
                messageHistory.push_back(GREEN + std::string("[File received successfully!]") + RESET);
            }
            redrawScreen();
        } else {
            // Add formatted message to history
            {
                std::lock_guard<std::mutex> lock(historyMutex);
                messageHistory.push_back(formatMessage(message));
            }
            redrawScreen();
        }
    }
}

// ─────────────────────────────────────────
// Main
// ─────────────────────────────────────────
int main() {
    // Create socket
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket == -1) {
        std::cout << RED << "Socket creation failed!" << RESET << std::endl;
        return 1;
    }

    // Connect to server
    sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    if (connect(clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == -1) {
        std::cout << RED << "Connection failed!" << RESET << std::endl;
        return 1;
    }

    // Clear screen and show header
    std::cout << "\033[2J\033[H";
    printHeader();
    std::cout << GREEN << "Connected to ChatFlow server!\n" << RESET;

    // Get username from server prompt
    char buffer[1024] = {0};
    recv(clientSocket, buffer, sizeof(buffer), 0);
    std::cout << CYAN << std::string(buffer) << RESET;

    // Send username
    std::string username;
    std::getline(std::cin, username);
    send(clientSocket, username.c_str(), username.size(), 0);

    // Start receive thread
    std::thread(receiveMessages, clientSocket).detach();

    // Small delay for join message to arrive
    usleep(200000);
    redrawScreen();

    // ─────────────────────────────────────
    // Main input loop
    // ─────────────────────────────────────
    std::string message;
    while (true) {
        // Read input character by character
        // so we can show what user is typing
        char c;
        currentInput = "";

        while (true) {
            c = getchar();

            // Enter pressed — send message
            if (c == '\n') break;

            // Backspace
            if (c == 127 || c == '\b') {
                if (!currentInput.empty()) {
                    currentInput.pop_back();
                }
            } else {
                currentInput += c;
            }

            // Redraw with current typing shown
            redrawScreen();
        }

        message = currentInput;
        currentInput = "";

        if (message == "/quit") break;
        if (message.empty()) continue;

        // Handle file send
        if (message.substr(0, 5) == "/send") {
            std::istringstream ss(message);
            std::string cmd, target, filePath;
            ss >> cmd >> target;
            std::getline(ss, filePath);
            if (!filePath.empty() && filePath[0] == ' ')
                filePath = filePath.substr(1);

            // Tell server
            send(clientSocket, message.c_str(), message.size(), 0);

            // Wait for ready signal
            char readyBuf[1024] = {0};
            recv(clientSocket, readyBuf, sizeof(readyBuf), 0);

            // Show in history
            {
                std::lock_guard<std::mutex> lock(historyMutex);
                messageHistory.push_back(GREEN + std::string("[Sending file: ") + filePath + "]" + RESET);
            }
            redrawScreen();

            // Send file
            sendFile(clientSocket, filePath);

            {
                std::lock_guard<std::mutex> lock(historyMutex);
                messageHistory.push_back(GREEN + std::string("[File sent successfully!]") + RESET);
            }

        } else {
            // Show your own message in history
            {
                std::lock_guard<std::mutex> lock(historyMutex);
                messageHistory.push_back(std::string(BOLD) + GREEN + "You: " + RESET + message);
            }

            send(clientSocket, message.c_str(), message.size(), 0);
        }

        redrawScreen();
    }

    close(clientSocket);
    return 0;
}