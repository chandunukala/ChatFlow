// sha_test.cpp
#include <iostream>
#include <openssl/sha.h>
#include <cstring>

int main() {
    const char* data = "Hello ChatFlow!";
    unsigned char hash[SHA256_DIGEST_LENGTH];

    SHA256((unsigned char*)data, strlen(data), hash);

    std::cout << "SHA256: ";
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        printf("%02x", hash[i]);
    }
    std::cout << std::endl;

    return 0;
}
