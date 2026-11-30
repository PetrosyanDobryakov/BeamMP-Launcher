/*
 Copyright (C) 2024 BeamMP Ltd., BeamMP team and contributors.
 Licensed under AGPL-3.0 (or later), see <https://www.gnu.org/licenses/>.
 SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "LeagueServer.h"
#include "Logger.h"
#include "Utils.h"

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <windows.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <signal.h>
#endif

namespace fs = std::filesystem;

static const char* kPlaceholder = "PASTE-KEY-HERE";

static const char* kConfigTemplate = R"TOML([General]
AuthKey = 'PASTE-KEY-HERE'
Private = true
Port = 30814
MaxPlayers = 12
MaxCars = 12
Map = '/levels/gridmap_v2/info.json'
Name = 'league-server'
Description = 'League server'
AllowGuests = false
LogChat = true
Debug = true
ResourceFolder = 'Resources'
)TOML";

#if defined(_WIN32)
static PROCESS_INFORMATION g_srv = {};
static bool g_hasServer = false;
#else
static pid_t g_srvPid = -1;
#endif

std::filesystem::path LeagueServer::ServerDir() {
    // <launcher-dir>/server
    return fs::current_path() / "server";
}

bool LeagueServer::IsRunning(unsigned short port) {
#if defined(_WIN32)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }
    u_long mode = 1;
    ioctlsocket(s, FIONBIO, &mode);
    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    connect(s, (sockaddr*)&addr, sizeof(addr));
    fd_set wfds;
    FD_ZERO(&wfds);
    FD_SET(s, &wfds);
    timeval tv { 1, 0 };
    bool ok = select(0, nullptr, &wfds, nullptr, &tv) > 0;
    closesocket(s);
    WSACleanup();
    return ok;
#else
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0)
        return false;
    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bool ok = connect(s, (sockaddr*)&addr, sizeof(addr)) == 0;
    close(s);
    return ok;
#endif
}

void LeagueServer::EnsureConfig() {
    fs::path dir = ServerDir();
    std::error_code ec;
    fs::create_directories(dir / "Resources" / "Client", ec);
    fs::create_directories(dir / "Resources" / "Server", ec);
    fs::path cfg = dir / "ServerConfig.toml";
    if (!fs::exists(cfg)) {
        std::ofstream f(cfg);
        f << kConfigTemplate;
        f.close();
        info("Created server/ServerConfig.toml from template");
    }
    // check placeholder
    std::ifstream f(cfg);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    if (content.find(kPlaceholder) != std::string::npos) {
        warn("No AuthKey in server/ServerConfig.toml.");
        info("Get a free key at https://keymaster.beammp.com/ and paste it here:");
        std::string key;
        std::getline(std::cin, key);
        // trim spaces
        key.erase(0, key.find_first_not_of(" \t\r\n\"'"));
        key.erase(key.find_last_not_of(" \t\r\n\"'") + 1);
        if (key.length() == 36) {
            size_t pos = content.find(kPlaceholder);
            content.replace(pos, std::string(kPlaceholder).length(), key);
            std::ofstream o(cfg, std::ios::trunc);
            o << content;
            o.close();
            info("AuthKey saved.");
        } else {
            error("Key must be 36 characters, keeping placeholder. Server will not start without it.");
        }
    }
}

bool LeagueServer::Start() {
    if (IsRunning()) {
        info("Server is already running (port 30814 answers).");
        return true;
    }
    EnsureConfig();
    fs::path dir = ServerDir();
#if defined(_WIN32)
    fs::path exe = dir / "BeamMP-Server.exe";
#else
    fs::path exe = dir / "BeamMP-Server";
#endif
    if (!fs::exists(exe)) {
        error("Server binary not found. Put BeamMP-Server(.exe) into the server/ folder next to the launcher.");
        return false;
    }
#if defined(_WIN32)
    STARTUPINFOW si {};
    si.cb = sizeof(si);
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    if (CreateProcessW(exe.wstring().c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr,
            dir.wstring().c_str(), &si, &g_srv)) {
        g_hasServer = true;
        CloseHandle(g_srv.hThread);
        info("Server started.");
        return true;
    }
    error("Failed to start server.");
    return false;
#else
    pid_t pid = fork();
    if (pid == 0) {
        if (chdir(dir.string().c_str()) != 0)
            _exit(1);
        execl(exe.string().c_str(), exe.string().c_str(), (char*)nullptr);
        _exit(1);
    }
    if (pid > 0) {
        g_srvPid = pid;
        info("Server started.");
        return true;
    }
    error("Failed to start server.");
    return false;
#endif
}

void LeagueServer::Stop() {
#if defined(_WIN32)
    if (g_hasServer) {
        TerminateProcess(g_srv.hProcess, 0);
        CloseHandle(g_srv.hProcess);
        g_hasServer = false;
        info("Server stopped.");
    } else if (IsRunning()) {
        warn("Server runs outside this launcher (started manually). Close its window to stop it.");
    } else {
        info("Server is not running.");
    }
#else
    if (g_srvPid > 0) {
        kill(g_srvPid, SIGTERM);
        g_srvPid = -1;
        info("Server stopped.");
    } else if (IsRunning()) {
        warn("Server runs outside this launcher. Stop it manually.");
    } else {
        info("Server is not running.");
    }
#endif
}

void LeagueServer::ShowLog(int lines) {
    fs::path log = ServerDir() / "Server.log";
    std::ifstream f(log);
    if (!f.is_open()) {
        warn("No server/Server.log yet. Start the server first.");
        return;
    }
    std::vector<std::string> all;
    std::string line;
    while (std::getline(f, line))
        all.push_back(line);
    size_t from = all.size() > (size_t)lines ? all.size() - lines : 0;
    // LEAGUE: вывод через wcout — stdout в Unicode-режиме (см. InitLauncher)
    for (size_t i = from; i < all.size(); ++i)
        std::wcout << Utils::ToWString(all[i]) << std::endl;
}
