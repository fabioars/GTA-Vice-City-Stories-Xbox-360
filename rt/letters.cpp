// Russian and Japanese letters in the game's own three fonts (ui/mkfonts.py makes them): glyph records in the port's memory, pictures for the graphics side.
#include "port.h"
#include "../gen/protos.h"
#include <string.h>
enum { AT = PORT_RAM + 0xd0000 }; static std::vector<u16> g_at; static u32 g_nl, g_nb; static u16 g_ids[4]; AltFont g_alt[3]; bool g_altfont;
static u32 r32(const u8 *p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; } static u32 r16(const u8 *p) { return p[0] << 8 | p[1]; }
void letters_open() {      // after the language is known, before the game runs
    if (g_lang != 6 && g_lang != 7 && g_lang != 9) return; FILE *f = fopen((g_root + (g_lang == 9 ? "game/fonts/polish.fnt" : g_lang == 7 ? "game/fonts/russian.fnt" : "game/fonts/japanese.fnt")).c_str(), "rb"); if (!f) { LOG("no letters for this language"); return; }
    u8 h[72]; if (fread(h, 1, 72, f) != 72 || memcmp(h, "VFNT", 4)) { fclose(f); return; } g_nl = r32(h + 4); g_nb = r32(h + 8); u32 n = g_nl + g_nb, cb = (n * 2 + 3) & ~3, gb = (n * 42 + 3) & ~3; if (n > 4000 || n * 42 > 0x30000) { fclose(f); return; }
    std::vector<u8> b(cb + gb); if (fread(b.data(), 1, b.size(), f) != b.size()) { fclose(f); return; } g_at.assign(65536, 0xffff); for (u32 i = 0; i < n; i++) g_at[r16(&b[i * 2])] = i; for (u32 i = 0; i < 3 * n * 7; i++) S16(AT + i * 2, r16(&b[cb + i * 2]));
    for (int k = 0; k < 3; k++) { const u8 *q = h + 12 + k * 20; AltFont &a = g_alt[k]; a = {r32(q), r32(q + 4), r32(q + 8), r32(q + 12), {}}; a.b.resize(r32(q + 16) / 2); if (fread(a.b.data(), 1, a.b.size() * 2, f) != a.b.size() * 2) { fclose(f); return; } const u16 one = 1; if (*(const u8 *)&one) for (u16 &x : a.b) x = x << 8 | x >> 8; }
    fclose(f); g_altfont = true; LOG("%u letters", g_nl);
}
static int kind(u32 font) { int t = (s8)L8(font + 16); return t == 1 ? 0 : t == 0 ? 1 : 2; }
extern "C" u32 f_48afd788(Ctx *c, u32 sp, u32 r4, u32 r5) { if (!g_altfont) return o_48afd788(c, sp, r4, r5); u32 i = g_at[r5 & 0xffff]; if (i == 0xffff) i = g_at['?']; return AT + (kind(r4) * (g_nl + g_nb) + i) * 14; }
// The buttons the PSP never had: LB RB LT RT, the sticks, their clicks and pushes, the D-pad's ways. Each is a capital between tildes (ui/mkbuttons.py has the list, ui/mktext.py writes them). The game asks here for any such letter that is no colour and draws what it is given, white, as it does Y X A B.
// Each is 22 wide: eight in the free end of the last row of the game's first font, the rest in a row of the port's own under it (x360/gx.cpp draws them there). Only that font has buttons; the languages with letters of their own carry them in their .fnt (ui/fntbuttons.py).
static const char kKeys[] = "CDEFGHIJKLMNPQRUVWA";
static u32 key_button(u32 ch) { const char *q = ch && ch < 128 ? strchr(kKeys, (int)ch) : nullptr; if (!q) return 0; static bool made; if (!made) { made = true; for (u32 i = 0; kKeys[i]; i++) { const u16 r[7] = {0, 22, 0, 23, (u16)kKeys[i], (u16)(i < 8 ? 66 + i * 22 : (i - 8) * 22), (u16)(i < 8 ? 230 : 256)}; for (int j = 0; j < 7; j++) S16(AT + i * 14 + j * 2, r[j]); } } return AT + (u32)(q - kKeys) * 14; }
extern "C" u32 f_48afd854(Ctx *c, u32 sp, u32 r4, u32 r5) { if (!g_altfont) { u32 k = kind(r4) ? 0 : key_button(r5 & 0xffff); return k ? k : o_48afd854(c, sp, r4, r5); } u32 i = g_at[0xe000 + (r5 & 0xff)]; if (i == 0xffff) return o_48afd854(c, sp, r4, r5); return AT + (kind(r4) * (g_nl + g_nb) + i) * 14; }
// The file of the game's words: its five names all give way to the one of the port's language
extern "C" void f_489f656c(Ctx *c, u32 sp, u32 r4, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    static const char *const n[LANGS] = {"PORTUGU.GXT", "ENGLISH.GXT", "SPANISH.GXT", "FRENCH.GXT", "GERMAN.GXT", "ITALIAN.GXT", "JAPANES.GXT", "RUSSIAN.GXT", "FILIPIN.GXT", "POLISH.GXT"}; for (int i = 0; i < 5; i++) to_guest(0x48bb1d60 - 9728 + i * 12, n[g_lang], strlen(n[g_lang]) + 1); LOG("words: %s", n[g_lang]); o_489f656c(c, sp, r4, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19);
}
extern "C" u32 f_48973874(Ctx *c, u32 sp, u32 r4) { return o_48973874(c, sp, r4) << (g_altfont && g_lang == 6 ? 2 : 0); }      // the size letters are counted against: 16-bit places reach no further than twice it
extern "C" u32 f_48973884(Ctx *c, u32 sp, u32 r4) { return o_48973884(c, sp, r4) << (g_altfont && g_lang == 6 ? 2 : 0); }
