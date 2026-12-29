// The port's own matches for two on one screen: what is chosen, and what each half shows of them (match.inc plays them, match_ui.inc draws).
#pragma once
#include "rt.h"
#include <string>
#include <vector>
enum { MT_FREE, MT_DEATH, MT_GUN, MT_FLAG, MT_RACE, MT_VAN, MT_TANK, MT_HUNT, MT_COPS, MT_CHAOS, MT_WAVES, MT_N };
enum { PLACES = 10 }; extern const char *const kPlace[PLACES];
struct Rules { int mode = MT_FREE, place = 0, goal[MT_N] = {0, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0}, mins[MT_N] = {0, 2, 0, 2, 0, 2, 2, 2, 0, 1, 0}, car[2] = {2, 99}, skin[2] = {0, 1}; }; extern Rules g_rules;
extern volatile int g_match;      // 0 none, 1 asked for, 2 on
int goal_of(int mode, int k), mins_of(int k); enum { GOALS = 4, MINS = 5 };
extern const short kSkins[]; extern const int kSkinsN; int car_id(int k), cheat_cars(); bool car_road(int k); const char *cheat_car(int k);
void match_ask(); void match_drop();
enum { I_NONE, I_FLAG, I_DOT, I_SKULL, I_CAR, I_GUN, I_CHECK, I_STAR, I_TANK };
struct Mark { float x, y, d; u32 col; int icon; std::string name; };      // where it is on the sheet
struct Half2 { std::vector<Mark> m; std::string big, line; u32 col = ~0u; int age = 0; std::string score; };
struct Show { bool on = false; int mode = 0, count = 0, left = -1, over = -1; int pts[2] = {}, goal = 0; Half2 h[2]; bool swap = false; }; bool match_show(Show &s);      // over: -1 no, 0/1 who won, 2 nobody, 3 both, 4 both lost
