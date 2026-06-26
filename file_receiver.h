#pragma once
#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <openssl/sha.h>
#include <sys/socket.h>

// ─────────────────────────────────────────
// Receive full N bytes from socket
// recv() may return partial data — this
// keeps reading until we have exactly N bytes
// ─────────────────────────────────────────
bool recvAll(int socket, char* buffer, int size) {
    int totalReceived = 0;
    while (totalReceived < size) {
        int bytes = recv(socket, buffer + totalReceived, size - totalReceived, 0);
        if (bytes <= 0) return false;
        totalReceived += bytes;
    }
    return true;
}

// ─────────────────────────────────────────
// Receive a file from socket
// Receives: metadata → chunks → verifies SHA
// ─────────────────────────────────────────
bool receiveFile(int socket, const std::string& saveDir) {

    // ── Step 1: Receive metadata size ──
    int metaSize = 0;
    if (!recvAll(socket, (char*)&metaSize, sizeof(int))) {
        std::cout << "Failed to receive metadata size!" << std::endl;
        return false;
    }

    // ── Step 2: Receive metadata ──
    char metaBuffer[512] = {0};
    if (!recvAll(socket, metaBuffer, metaSize)) {
        std::cout << "Failed to receive metadata!" << std::endl;
        return false;
    }

    // ── Step 3: Parse metadata ──
    // "FILENAME:photo.jpg\nSIZE:204800\n"
    std::string metadata(metaBuffer, metaSize);
    std::string fileName, fileSize_str;

    // Extract filename
    int fnStart = metadata.find("FILENAME:") + 9;
    int fnEnd   = metadata.find("\n", fnStart);
    fileName    = metadata.substr(fnStart, fnEnd - fnStart);

    // Extract file size
    int fsStart    = metadata.find("SIZE:") + 5;
    int fsEnd      = metadata.find("\n", fsStart);
    fileSize_str   = metadata.substr(fsStart, fsEnd - fsStart);
    long fileSize  = std::stol(fileSize_str);

    std::cout << "\nReceiving file: " << fileName 
              << " (" << fileSize << " bytes)" << std::endl;

    // ── Step 4: Open output file ──
    std::string savePath = saveDir + "/" + fileName;
    std::ofstream outFile(savePath, std::ios::binary);
    if (!outFile.is_open()) {
        std::cout << "Could not create file: " << savePath << std::endl;
        return false;
    }

    // ── Step 5: Receive chunks ──
    long totalReceived = 0;
    int chunkNumber = 0;
    bool success = true;

    while (totalReceived < fileSize) {

        // Receive chunk size (4 bytes)
        int chunkSize = 0;
        if (!recvAll(socket, (char*)&chunkSize, sizeof(int))) {
            success = false;
            break;
        }

        // Receive SHA256 hash (32 bytes)
        unsigned char receivedHash[SHA256_DIGEST_LENGTH];
        if (!recvAll(socket, (char*)receivedHash, SHA256_DIGEST_LENGTH)) {
            success = false;
            break;
        }

        // Receive chunk data
        char chunk[1024] = {0};
        if (!recvAll(socket, chunk, chunkSize)) {
            success = false;
            break;
        }

        // ── Step 6: Verify SHA256 ──
        unsigned char computedHash[SHA256_DIGEST_LENGTH];
        SHA256((unsigned char*)chunk, chunkSize, computedHash);

        if (memcmp(receivedHash, computedHash, SHA256_DIGEST_LENGTH) != 0) {
            std::cout << "❌ Chunk " << chunkNumber << " corrupted!" << std::endl;
            success = false;
            break;
        }

        // Write verified chunk to file
        outFile.write(chunk, chunkSize);
        totalReceived += chunkSize;
        chunkNumber++;

        // Show progress
        int progress = (int)((totalReceived * 100) / fileSize);
        std::cout << "\rProgress: " << progress << "%" << std::flush;
    }

    outFile.close();

    if (success) {
        std::cout << "\n✅ File received and verified: " << savePath << std::endl;
    } else {
        std::cout << "\n❌ File transfer failed!" << std::endl;
    }

    return success;
}