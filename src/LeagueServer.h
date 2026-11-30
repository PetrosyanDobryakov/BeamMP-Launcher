/*
 Copyright (C) 2024 BeamMP Ltd., BeamMP team and contributors.
 Licensed under AGPL-3.0 (or later), see <https://www.gnu.org/licenses/>.
 SPDX-License-Identifier: AGPL-3.0-or-later

 LEAGUE: minimal server panel for the league launcher.
 - Starts/stops a bundled BeamMP-Server.exe from ./server/
 - First run: creates ServerConfig.toml from template, asks for keymaster AuthKey
 - Non-interference: everything lives next to LeagueLauncher.exe, stock files untouched
*/

#pragma once

#include <filesystem>
#include <string>

namespace LeagueServer {
// Is something already listening on the local server port?
bool IsRunning(unsigned short port = 30814);
// Start bundled server (server/BeamMP-Server.exe). Returns true if started or already running.
bool Start();
// Stop server started by us (or tell user to close its window if external).
void Stop();
// Print last lines of server/Server.log
void ShowLog(int lines = 30);
// Ask for keymaster AuthKey if config still has placeholder
void EnsureConfig();
std::filesystem::path ServerDir();
} // namespace LeagueServer
