// Drawing of our own over the game's picture (x360/over.inc): a sheet of 1280 by 720, colours A8R8G8B8. Only inside g_overlay or ov_frame.
#pragma once
#include "rt.h"
extern void (*volatile g_overlay)();
void ov_rect(float x, float y, float w, float h, u32 c0, u32 c1); inline void ov_rect(float x, float y, float w, float h, u32 c) { ov_rect(x, y, w, h, c, c); }
float ov_width(const std::string &s, float px); void ov_text(float x, float y, float px, u32 c, const std::string &s, int al = 0, float skew = 0);
bool ov_pic(u32 id, float x, float y, float w, float h, u32 c = ~0u); bool ov_raw(u32 id, u32 w, u32 h, const u32 *px);
enum { BT_Y, BT_X, BT_A, BT_B }; void ov_button(int k, float x, float y, float s); void ov_frame(void (*f)());
