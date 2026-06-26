#pragma once
#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <openssl/sha.h>
#include <sys/socket.h>

// Size of each chunk we send
const int CHUNK_SIZE = 1024;

// ─────────────────────────────────────────
// Compute SHA256 of a buffer
// Returns 32 raw bytes in 'hash'
// ─────────────────────────────────────────
void computeSHA256(const char* data, int size, unsigned char* hash) {
    SHA256((unsigned char*)data, size, hash);
}

// ─────────────────────────────────────────
// Send a file to a socket
// Sends: metadata → chunks (each with SHA)
// ─────────────────────────────────────────
bool sendFile(int socket, const std::string& filePath) {

    // ── Step 1: Open the file ──
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        std::cout << "Could not open file: " << filePath << std::endl;
        return false;
    }

    // ── Step 2: Get file size ──
    file.seekg(0, std::ios::end);       // seek to end
    long fileSize = file.tellg();       // get position = file size
    file.seekg(0, std::ios::beg);       // seek back to start

    // ── Step 3: Extract filename from path ──
    // "/home/sindhu/photo.jpg" → "photo.jpg"
    std::string fileName = filePath.substr(filePath.find_last_of("/\\") + 1);

    // ── Step 4: Send metadata ──
    // Format: "FILENAME:photo.jpg\nSIZE:204800\n"
    std::string metadata = "FILENAME:" + fileName + "\nSIZE:" + std::to_string(fileSize) + "\n";
    int metaSize = metadata.size();

    // Send metadata size first (4 bytes)
    send(socket, &metaSize, sizeof(int), 0);
    // Then send metadata itself
    send(socket, metadata.c_str(), metaSize, 0);

    std::cout << "Sending: " << fileName 
              << " (" << fileSize << " bytes)" << std::endl;

    // ── Step 5: Send chunks ──
    char chunk[CHUNK_SIZE];
    long totalSent = 0;
    int chunkNumber = 0;

    while (totalSent < fileSize) {

        // Read one chunk from file
        file.read(chunk, CHUNK_SIZE);
        int bytesRead = file.gcount(); // how many bytes actually read

        // Compute SHA256 of this chunk
        unsigned char hash[SHA256_DIGEST_LENGTH];
        computeSHA256(chunk, bytesRead, hash);

        // Send chunk size (4 bytes)
        send(socket, &bytesRead, sizeof(int), 0);

        // Send SHA256 hash (32 bytes)
        send(socket, hash, SHA256_DIGEST_LENGTH, 0);

        // Send actual chunk data
        send(socket, chunk, bytesRead, 0);

        totalSent += bytesRead;
        chunkNumber++;

        // Show progress
        int progress = (int)((totalSent * 100) / fileSize);
        std::cout << "\rProgress: " << progress << "%" << std::flush;
    }

    std::cout << "\nFile sent successfully!" << std::endl;
    file.close();
    return true;
}