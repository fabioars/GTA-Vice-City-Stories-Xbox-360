#pragma once
// What each button does: the player's own choice (film.cpp shows and changes it), turned into the port's usual layout before anything else reads the pad.
enum { K_RUN, K_JUMP, K_FIRE, K_AIM, K_ACT, K_NEXT, K_PREV, K_BACK, K_ENTER, K_CAM, C_GAS, C_BRAKE, C_HAND, C_SIDE, C_LEFT, C_RIGHT, C_SHOOT, C_FIRE, C_HORN, C_BACK, C_MIS, C_ENTER, C_CAM, KEYS, FOOT = C_GAS };
enum { PAD_LT = 1 << 14, PAD_RT = 1 << 15,      // the triggers, as buttons
       SEE_L = 1 << 14, SEE_R = 1 << 15 };      // in the usual layout: a look to either side
enum { SCHEMES = 4 }; extern u32 g_key[KEYS]; extern int g_scheme;      // SCHEMES: the player's own
void keys_scheme(int k); void keys_set(int act, u32 button); bool keys_fit(); std::string key_name(u32 m);
