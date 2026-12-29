#pragma once
#include "rt.h"
#include <string>
#include <vector>
struct Said { int x, y, al; u32 col; std::string s; int who = -1; }; bool room_said(std::vector<Said> &v); void room_frame();      // what the game has written of the room in its last picture; from the game's thread, once for each
