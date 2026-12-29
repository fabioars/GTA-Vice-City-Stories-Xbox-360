// Drawing of our own over the game's picture (x360/over.inc): a sheet of 1280 by 720, colours A8R8G8B8. Only inside g_overlay or ov_frame.
#pragma once
#include "rt.h"
extern void (*volatile g_overlay)();
void ov_rect(float x, float y, float w, float h, u32 c0, u32 c1); inline void ov_rect(float x, float y, float w, float h, u32 c) { ov_rect(x, y, w, h, c, c); }
float ov_width(const std::string &s, float px); void ov_text(float x, float y, float px, u32 c, const std::string &s, int al = 0, float skew = 0);
bool ov_pic(u32 id, float x, float y, float w, float h, u32 c = ~0u); bool ov_raw(u32 id, u32 w, u32 h, const u32 *px);
enum { BT_Y, BT_X, BT_A, BT_B, BT_LB, BT_RB, BT_LT, BT_RT, BT_LS, BT_RS, BT_L3, BT_R3, BT_DPAD, BT_UP, BT_DOWN, BT_LEFT, BT_RIGHT, BT_LR, BT_UD, BT_BACK, BT_START, BT_LS_LR, BT_LS_UD, BT_LS_L, BT_LS_R, BT_LS_U, BT_LS_D, BT_RS_U, BT_RS_D, BT_RS_L, BT_RS_R, BT_RS_LR, BT_RS_UD, BT_N }; void ov_button(int k, float x, float y, float s);
// A button inside a text: the letter U+E000 + BT_..., which ov_text draws as its picture and ov_width counts. bt_keys turns the names at the head of a hint ("LT / RT", "A", "< >") into them.
inline std::string bt_text(int k) { return std::string("\xee\x80") + (char)(0x80 + k); } std::string bt_keys(const std::string &names); void ov_frame(void (*f)());
