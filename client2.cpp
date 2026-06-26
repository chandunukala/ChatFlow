#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <thread>
#include <string>
#include <sstream>
#include "file_sender.h"
#include "file_receiver.h"

int globalSocket;

void receiveMessages(int clientSocket) {
    char buffer[1024];
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesReceived <= 0) {
            std::cout << "Disconnected from server." << std::endl;
            break;
        }

        std::string message(buffer, bytesReceived);

        // Check if incoming file transfer
        if (message == "FILE_INCOMING") {
            std::cout << "Incoming file! Receiving..." << std::endl;
            receiveFile(clientSocket, ".");  // save in current directory
        } else {
            std::cout << message << std::endl;
        }
    }
}

int main() {
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket == -1) {
        std::cout << "Socket creation failed!" << std::endl;
        return 1;
    }

    sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    if (connect(clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == -1) {
        std::cout << "Connection failed!" << std::endl;
        return 1;
    }

    globalSocket = clientSocket;

    // Start receive thread
    std::thread(receiveMessages, clientSocket).detach();

    // Main thread — send messages
    std::string message;
    while (true) {
        std::getline(std::cin, message);
        if (message == "/quit") break;

        // Check if file send command
        if (message.substr(0, 5) == "/send") {
            // "/send Ravi /home/sindhu/photo.jpg"
            std::istringstream ss(message);
            std::string cmd, target, filePath;
            ss >> cmd >> target >> filePath;

            // Tell server about the file transfer
            send(clientSocket, message.c_str(), message.size(), 0);

            // Wait for server's ready signal
            char buffer[1024] = {0};
            recv(clientSocket, buffer, sizeof(buffer), 0);
            std::cout << std::string(buffer) << std::endl;

            // Now send the actual file
            sendFile(clientSocket, filePath);
        } else {
            send(clientSocket, message.c_str(), message.size(), 0);
        }
    }

    close(clientSocket);
    return 0;
}