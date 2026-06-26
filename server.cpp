#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>
#include <thread>
#include <map>
#include <mutex>
#include <string>
#include <sstream>
#include "file_receiver.h"
#include "file_sender.h"
#include <ctime>
#include <fstream>

std::map<std::string, int> clients;
std::mutex clientsMutex;

void saveToHistory(const std::string& message) {
    std::ofstream historyFile("chatflow_history.txt", std::ios::app);
    if (historyFile.is_open()) {
        historyFile << message << std::endl;
        historyFile.close();
    }
}

std::string getCurrentTime() {
    time_t now = time(0);
    tm* localTime = localtime(&now);
    char timeBuffer[10];
    strftime(timeBuffer, sizeof(timeBuffer), "%H:%M:%S", localTime);
    return std::string("[") + timeBuffer + "]";
}

void broadcastMessage(const std::string& message, const std::string& senderName) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    for (auto& pair : clients) {
        if (pair.first != senderName) {
            send(pair.second, message.c_str(), message.size(), 0);
        }
    }
}

void privateMessage(const std::string& targetName,
                    const std::string& message,
                    const std::string& senderName) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    if (clients.find(targetName) == clients.end()) {
        std::string error = "[Server]: User '" + targetName + "' not found!";
        send(clients[senderName], error.c_str(), error.size(), 0);
        return;
    }
    std::string timestamp = getCurrentTime();
    std::string formatted =  timestamp + "[Private from " + senderName + "]: " + message;
    send(clients[targetName], formatted.c_str(), formatted.size(), 0);
    saveToHistory(formatted); 
}

void handlePrivateCommand(const std::string& input, const std::string& senderName) {
    std::istringstream ss(input);
    std::string command, target, message;
    ss >> command;
    ss >> target;
    std::getline(ss, message);
    if (!message.empty() && message[0] == ' ') message = message.substr(1);
    if (target.empty() || message.empty()) {
        std::lock_guard<std::mutex> lock(clientsMutex);
        std::string error = "[Server]: Usage: /msg <username> <message>";
        send(clients[senderName], error.c_str(), error.size(), 0);
        return;
    }
    privateMessage(target, message, senderName);
}

// ─────────────────────────────────────────
// Handle file send command
// "/send Ravi photo.jpg"
// Server tells Ravi → incoming file
// Then receives file and forwards to Ravi
// ─────────────────────────────────────────
void handleFileCommand(const std::string& input, const std::string& senderName, int senderSocket) {
    std::istringstream ss(input);
    std::string command, target, fileName;
    ss >> command;   // /send
    ss >> target;    // Ravi
    ss >> fileName;  // photo.jpg

    // Check target exists
    int targetSocket = -1;
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        if (clients.find(target) == clients.end()) {
            std::string error = "[Server]: User '" + target + "' not found!";
            send(senderSocket, error.c_str(), error.size(), 0);
            return;
        }
        targetSocket = clients[target];
    }

    // Notify target — incoming file
    std::string notify = "[Server]: " + senderName + 
                         " is sending you a file: " + fileName;
    send(targetSocket, notify.c_str(), notify.size(), 0);

    // Tell sender to start sending
    std::string ready = "[Server]: Ready! Start sending " + fileName;
    send(senderSocket, ready.c_str(), ready.size(), 0);

    // Receive file from sender, save to /tmp
    std::cout << "Receiving file from " << senderName << std::endl;
    receiveFile(senderSocket, "/tmp");

    std::string baseName = fileName.substr(fileName.find_last_of("/\\") + 1);
    std::string savedPath = "/tmp/" + baseName;  // ✅ just the filename

    // Now forward saved file to target
    // std::string savedPath = "/tmp/" + fileName;
    std::string forwardNotify = "FILE_INCOMING";
    send(targetSocket, forwardNotify.c_str(), forwardNotify.size(), 0);

    // Small delay to let target prepare
    usleep(100000);  // 100ms

    sendFile(targetSocket, savedPath);
}

void handleClient(int clientSocket) {
    char buffer[1024];
    std::string username;

    // Ask for username
    std::string prompt = "[Server]: Enter your username: ";
    send(clientSocket, prompt.c_str(), prompt.size(), 0);

    memset(buffer, 0, sizeof(buffer));
    int bytes = recv(clientSocket, buffer, sizeof(buffer), 0);
    if (bytes <= 0) { close(clientSocket); return; }

    username = std::string(buffer, bytes);
    if (!username.empty() && username.back() == '\n') username.pop_back();
    if (!username.empty() && username.back() == '\r') username.pop_back();

    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        clients[username] = clientSocket;
    }

    std::cout << username << " joined!" << std::endl;
   
    std::string joinMsg = getCurrentTime()+"[Server]: " + username + " joined the chat!";
    broadcastMessage(joinMsg, username);
    saveToHistory(joinMsg);

    // Message loop
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);

        if (bytesReceived <= 0) {
            std::cout << username << " disconnected!" << std::endl;
            {
                std::lock_guard<std::mutex> lock(clientsMutex);
                clients.erase(username);
            }
            std::string leaveMsg = getCurrentTime() + "[Server]: " + username + " left the chat!";
            broadcastMessage(leaveMsg, username);
            saveToHistory(leaveMsg);
            close(clientSocket);
                break;
        }

        std::string message(buffer, bytesReceived);
        if (!message.empty() && message.back() == '\n') message.pop_back();
        if (!message.empty() && message.back() == '\r') message.pop_back();

        if (message.substr(0, 5) == "/send") {
            // File transfer command
            handleFileCommand(message, username, clientSocket);
        } else if (message.substr(0, 4) == "/msg") {
            handlePrivateCommand(message, username);
        } else {
            std::string formatted = "[" + username + "]: " + message;
            std::cout << formatted << std::endl;
            broadcastMessage(formatted, username);
            saveToHistory(formatted);
        }
    }
}

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(8080);

    bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    listen(serverSocket, 10);

    std::ofstream historyFile("chatflow_history.txt", std::ios::app);
    if (historyFile.is_open()) {
    historyFile << "\n====== ChatFlow Session Started: " 
                << getCurrentTime() << " ======\n" << std::endl;
    historyFile.close();
   }
    
    std::cout << "ChatFlow server started on port 8080!" << std::endl;



    while (true) {
        sockaddr_in clientAddr;
        socklen_t clientSize = sizeof(clientAddr);
        int clientSocket = accept(serverSocket, (sockaddr*)&clientAddr, &clientSize);
        if (clientSocket == -1) continue;
        std::thread(handleClient, clientSocket).detach();
    }

    close(serverSocket);
    return 0;
}