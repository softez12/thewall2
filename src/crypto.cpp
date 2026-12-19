#include "crypto.hpp"
#include <bcrypt.h>
#include <vector>
#pragma comment(lib,"bcrypt.lib")
std::string sha256(const std::string& d) {
    BCRYPT_ALG_HANDLE a = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    DWORD cd = 0, cb = 0, co = 0;
    std::vector<BYTE> obj, hash;
    BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    BCryptGetProperty(a, BCRYPT_OBJECT_LENGTH, (PUCHAR)&co, sizeof(DWORD), &cd, 0);
    BCryptGetProperty(a, BCRYPT_HASH_LENGTH, (PUCHAR)&cb, sizeof(DWORD), &cd, 0);
    obj.resize(co); hash.resize(cb);
    BCryptCreateHash(a, &h, obj.data(), co, nullptr, 0, 0);
    BCryptHashData(h, (PUCHAR)d.data(), (ULONG)d.size(), 0);
    BCryptFinishHash(h, hash.data(), cb, 0);
    BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(a, 0);
    std::string o;
    const char* x = "0123456789abcdef";
    for (BYTE b : hash) { o.push_back(x[b >> 4]); o.push_back(x[b & 15]); }
    return o;
}
