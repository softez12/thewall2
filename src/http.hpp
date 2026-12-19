#pragma once
#include <string>
#include <windows.h>
#include <winhttp.h>
#include <vector>
inline std::string http_request(const std::wstring& m, const std::wstring& h,
    const std::wstring& p, const std::string& b = "",
    const std::wstring& ct = L"application/json", const std::wstring& au = L"") {
    std::string r;
    auto s = WinHttpOpen(L"W2/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return r;
    auto c = WinHttpConnect(s, h.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!c) { WinHttpCloseHandle(s); return r; }
    auto q = WinHttpOpenRequest(c, m.c_str(), p.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!q) { WinHttpCloseHandle(c); WinHttpCloseHandle(s); return r; }
    std::wstring hd = L"Content-Type: " + ct + L"\r\n";
    if (!au.empty()) hd += L"Authorization: Bearer " + au + L"\r\n";
    WinHttpAddRequestHeaders(q, hd.c_str(), -1L, WINHTTP_ADDREQ_FLAG_ADD);
    WinHttpSendRequest(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        (LPVOID)b.data(), (DWORD)b.size(), (DWORD)b.size(), 0);
    WinHttpReceiveResponse(q, nullptr);
    DWORD sz = 0;
    do {
        WinHttpQueryDataAvailable(q, &sz);
        if (!sz) break;
        std::vector<char> buf(sz);
        DWORD rd = 0;
        WinHttpReadData(q, buf.data(), sz, &rd);
        r.append(buf.data(), rd);
    } while (sz > 0);
    WinHttpCloseHandle(q); WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    return r;
}
