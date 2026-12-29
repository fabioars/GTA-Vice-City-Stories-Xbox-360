#pragma once
// What the lines written by hand in hooks.py call (rt/sixty.cpp).
#ifdef __cplusplus
extern "C" {
#endif
extern u32 g_vbls, g_ride; float rest_pedal(u32 car, float gas), aim_share(void), view_angle(float deg); void before_signs(Ctx *c, u32 sp); void mission_begins(void), mission_began(u32 script);
#ifdef __cplusplus
}
#endif
