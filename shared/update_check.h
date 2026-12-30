// SPDX-License-Identifier: GPL-2.0-or-later
// Procura versão nova na página de releases. Só avisa: nada é baixado nem instalado sozinho.
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#pragma comment(lib, "winhttp.lib")

namespace zosma {
inline constexpr const char* releasesPage = "https://github.com/1bytelabs/zl-link/releases/latest";

// A chave "Procurar ao abrir" vale para os dois plugins: ligada, a não ser que exista o marcador.
inline std::filesystem::path autoCheckMarker() {
    const wchar_t* base = _wgetenv(L"APPDATA");
    return std::filesystem::path(base ? base : L".") / L"ZL Link" / L"sem-busca-automatica";
}
inline bool autoCheckEnabled() { std::error_code e; return !std::filesystem::exists(autoCheckMarker(), e); }
inline void setAutoCheck(bool on) {
    std::error_code e;
    const auto marker = autoCheckMarker();
    if (on) std::filesystem::remove(marker, e);
    else { std::filesystem::create_directories(marker.parent_path(), e); std::ofstream file(marker); }
}

inline bool newerVersion(const std::string& found, const std::string& current) {
    int a[3] {}, b[3] {};
    std::sscanf(found.c_str(), "%d.%d.%d", &a[0], &a[1], &a[2]);
    std::sscanf(current.c_str(), "%d.%d.%d", &b[0], &b[1], &b[2]);
    for (int i = 0; i < 3; ++i) if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

// Devolve a versão da release mais recente, ou vazio se não deu para consultar.
inline std::string latestVersion() {
    std::string body, version;
    HINTERNET session = WinHttpOpen(L"ZL-Link", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!session) return version;
    WinHttpSetTimeouts(session, 3000, 3000, 3000, 4000);
    HINTERNET host = WinHttpConnect(session, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET request = host ? WinHttpOpenRequest(host, L"GET", L"/repos/1bytelabs/zl-link/releases/latest",
        nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;
    if (request && WinHttpSendRequest(request, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
        char chunk[4096];
        DWORD read = 0;
        while (body.size() < 1u << 20 && WinHttpReadData(request, chunk, sizeof(chunk), &read) && read) body.append(chunk, read);
    }
    for (HINTERNET handle : { request, host, session }) if (handle) WinHttpCloseHandle(handle);
    auto at = body.find("\"tag_name\"");
    if (at == std::string::npos) return version;
    at = body.find('"', body.find(':', at));
    if (at == std::string::npos) return version;
    for (++at; at < body.size() && body[at] != '"' && version.size() < 20; ++at)
        if (body[at] != 'v') version += body[at];
    return version;
}

// Os testes das telas fingem ser uma versão antiga, para desenhar o aviso de versão nova.
inline std::string runningOverride;

class UpdateCheck {
public:
    enum State { idle, checking, current, available, failed };
    ~UpdateCheck() { if (worker.joinable()) worker.join(); }
    void start(const std::string& running) {
        if (value == checking) return;
        if (worker.joinable()) worker.join();
        value = checking;
        worker = std::thread([this, running = runningOverride.empty() ? running : runningOverride] {
            const auto latest = latestVersion();
            { std::lock_guard<std::mutex> lock(mutex); found = latest; }
            value = latest.empty() ? failed : newerVersion(latest, running) ? available : current;
        });
    }
    State state() const { return static_cast<State>(value.load()); }
    std::string version() const { std::lock_guard<std::mutex> lock(mutex); return found; }
private:
    std::thread worker;
    std::atomic_int value { idle };
    mutable std::mutex mutex;
    std::string found;
};
}
