// What the port's own parts share: the language, the settings, the pages, what the menus ask of the game.
#pragma once
#include "rt.h"
enum { LANGS = 10, LATER = 8 }; extern int g_lang;      // Portuguese, English, Spanish, French, German, Italian, Japanese, Russian, Filipino, Polish
const char *tv(int k);      // the port's words for this game (menu.cpp)
enum { V_LOAD, V_SAVE, V_DEL, V_EMPTY, V_PICK, V_BACK, V_OVER, V_SURE, V_YES, V_NO, V_NOSAVES, V_SAVED, V_NOTSAVED, V_BROKEN, V_GOON, V_SLOT, V_GONE, V_MISSING, V_MISSOF, V_FIRST, V_COPY, V_EXIT, V_LOADING, V_HD, V_LIGHTS, V_DROPS, V_FOV, V_STORY_D, V_GUN3, V_RIOT, V_LINK_D, V_N };
// the settings, in save/config.txt
extern bool g_sixty, g_hd_on, g_lamps, g_drops_on, g_autosave, g_vib_on, g_invert, g_subs; extern float g_fov, g_sens; extern int g_bright, g_sfx, g_music; extern bool g_known;
void config(bool write); extern volatile bool g_sets_new;      // the game is to be told of them
// the pages over the game
enum { PG_STORY = 10, PG_CHEATS, PG_STATS, PG_COOP, PG_SURE, PG_KEYS, PG_SETS, PG_MATCH, PG_FRIEND }; extern volatile int g_page;
void port_overlay(); void before_game(); void choose_language(); void loading_draw(); void frame(void (*f)()); void autosaved();
extern volatile bool g_loading; void loading_show();      // on the main thread, till the game has something to show
void loading_ask(int who); void loading_done(int who); bool loading_on(); void loading_tick(); extern volatile u32 g_loads[2], g_word;
void ring_draw(float cx, float cy, u32 c); extern "C" { uint32_t plat_ms(void); void plat_sleep(uint32_t ms); }
// what is asked of the game (story.cpp)
extern int g_want; extern std::string g_want_save;
enum { CH_GOD, CH_AMMO, CH_LAW, CH_TOUGH, CH_GRIP, CH_GREEN, CH_MAD, CH_RIOT, CH_BLACK, CH_ARMED, CH_CLOCK, CH_ONOFF, CH_SPEED = CH_ONOFF, CH_STARS, CH_HOUR, CH_SKY, CH_HEALTH, CH_MONEY, CH_GUN1, CH_GUN2, CH_GUN3, CH_CAR, CH_SKIN, CH_BOOM, CH_OFF, CH_N };
extern bool g_cheat[CH_ONOFF]; extern int g_tempo, g_skies; void cheat_ask(int k, int v = 0); extern volatile int g_stars, g_hour; int cheat_cars(); const char *cheat_car(int k);
struct Stat { float prog; int missions, days, dead, jail, killed, cars, money; }; extern Stat g_stat;
// platform
void plat_pad2(Pad *p); void plat_rumble(float l, float r); void plat_quit(); void plat_restart(); void plat_signin(); bool plat_system_ui(); bool plat_who(); extern bool g_again; void plat_mute(bool on);
bool twin_start(); extern int g_split; extern volatile int g_lobby;      // two.cpp
// letters (letters.cpp)
struct AltFont { u32 hash, size, levels, units; std::vector<u16> b; }; extern AltFont g_alt[3]; extern bool g_altfont; void letters_open();
