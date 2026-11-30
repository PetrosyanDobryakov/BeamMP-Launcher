/*
 Copyright (C) 2024 BeamMP Ltd., BeamMP team and contributors.
 Licensed under AGPL-3.0 (or later), see <https://www.gnu.org/licenses/>.
 SPDX-License-Identifier: AGPL-3.0-or-later

 LEAGUE: menu in front of the stock flow.
 [1] Play  -> stock flow (install league mod, start game, connect loop)
 [2] Start/stop bundled server, view log, set league server IP
 Stock launcher files (Launcher.cfg, mods, cache) are never touched:
 we use our own cfg name and the same multiplayer/ clean-install pattern.
*/

#include "LeagueMenu.h"
#include "LeagueServer.h"
#include "Logger.h"
#include "Network/network.hpp"
#include "Options.h"
#include "Startup.h"
#include "Utils.h"

#include <fstream>
#include <iostream>

#if defined(_WIN32)
#include <windows.h>
#endif

void CopyToClipboard(const std::string& s) {
#if defined(_WIN32)
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1);
        if (h) {
            memcpy(GlobalLock(h), s.c_str(), s.size() + 1);
            GlobalUnlock(h);
            SetClipboardData(CF_TEXT, h);
        }
        CloseClipboard();
    }
#else
    (void)s;
#endif
}

static std::string PromptLeagueServer();

static std::string AskLeagueServer() {
    if (!options.league_server.empty())
        return options.league_server;
    return PromptLeagueServer();
}

static std::string PromptLeagueServer() {
    // LEAGUE: принимаем только вид ip:port, иначе меню превращается в "2"
    while (true) {
        warn("League server is not set (LeagueLauncher.cfg -> \"LeagueServer\": \"ip:port\").");
        info("Type league server address (e.g. 10.242.0.4:30814), empty = back:");
        std::string s;
        std::getline(std::cin, s);
        s.erase(0, s.find_first_not_of(" \t\r\n"));
        s.erase(s.find_last_not_of(" \t\r\n") + 1);
        if (s.empty())
            return "";
        auto colon = s.find_last_of(':');
        if (colon == std::string::npos || colon == 0 || colon + 1 >= s.size()) {
            error("Need ip:port format, e.g. 10.242.0.4:30814. Try again.");
            continue;
        }
        return s;
    }
}

static void SaveLeagueServer(const std::string& s) {
    options.league_server = s;
    // persist to LeagueLauncher.cfg (keep other keys untouched is overkill:
    // rewrite minimal cfg with current values)
    std::ofstream cfg("LeagueLauncher.cfg", std::ios::trunc);
    if (cfg.is_open()) {
        cfg << "{\n    \"Port\": " << options.port << ",\n    \"Build\": \"Default\",\n"
            << "    \"CachingDirectory\": \"./Resources\",\n"
            << "    \"LeagueServer\": \"" << s << "\"\n}";
        cfg.close();
    }
}

int LeagueMenu() {
    while (true) {
        // LEAGUE: stdout переведен в Unicode еще в InitLauncher,
        // поэтому меню только через wcout (narrow cout роняет CRT).
        std::wcout << L"\n===== LEAGUE LAUNCHER (BeamMP fork) =====\n"
                   << L"League server: " << Utils::ToWString(options.league_server.empty() ? "<not set>" : options.league_server) << L"\n"
                   << L"Bundled server: " << (LeagueServer::IsRunning() ? L"RUNNING" : L"stopped") << L"\n"
                   << L"[1] Play (install league mod, start game)\n"
                   << L"[2] My server: start\n"
                   << L"[3] My server: stop\n"
                   << L"[4] My server: show log\n"
                   << L"[5] Set league server address\n"
                   << L"[6] Restore official BeamMP mod (rollback)\n"
                   << L"[0] Exit\n"
                   << L"> " << std::flush;
        std::string choice;
        std::getline(std::cin, choice);
        if (choice == "1") {
            std::string srv = AskLeagueServer();
            if (srv.empty())
                continue;
            SaveLeagueServer(srv);
            CopyToClipboard(srv);
            info("Server address copied to clipboard: " + srv);
            info("After the game starts: Multiplayer -> Direct Connect -> paste (Ctrl+V) -> join.");
            return 1; // play
        } else if (choice == "2") {
            LeagueServer::Start();
        } else if (choice == "3") {
            LeagueServer::Stop();
        } else if (choice == "4") {
            LeagueServer::ShowLog();
        } else if (choice == "5") {
            std::string s = PromptLeagueServer();
            if (!s.empty())
                SaveLeagueServer(s);
        } else if (choice == "6") {
            RestoreStockMod();
        } else if (choice == "0") {
            return 0; // exit
        }
    }
}
