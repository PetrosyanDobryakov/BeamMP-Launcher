/* League menu: play / own server / exit.
   Stock flow (PreGame -> InitGame -> CoreNetwork) is reused unchanged,
   so game<->launcher protocol and non-interference guarantees stay intact. */

#pragma once
#include <string>

void CopyToClipboard(const std::string& s);
int LeagueMenu();
