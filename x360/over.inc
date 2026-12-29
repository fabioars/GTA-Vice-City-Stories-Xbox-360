// Flat pictures of our own over the game's, on a sheet of 1280 by 720.
#include "font.inc"
#include "../rt/over.h"
void (*volatile g_overlay)();
static Tex g_font; static std::unordered_map<u32, Tex> g_ownpic; static Tex *g_ot; static std::vector<u32> g_ov;
static void ov_flush() {
    u32 n = g_ov.size() / 6; if (!n) return; volatile u32 *m; u32 at = ring(n * NV, &m); if (at) {
        for (u32 i = 0; i < n * 6; i++) m[i] = g_ov[i]; xsdk_gpu_invalidate(at, n * NV);
        XsdkBlend b = {}; b.color_source = XSDK_BLEND_SRC_ALPHA; b.color_dest = XSDK_BLEND_ONE_MINUS_SRC_ALPHA; b.color_op = XSDK_BLEND_OP_ADD; b.alpha_source = 0; b.alpha_dest = 1; b.write_mask = 7; XsdkBlendState bs; xsdk_gpu_blend_state(&bs, &b); xsdk_gpu_set_blend(&bs);
        XsdkDepthStencil d = {}; d.depth_compare = 7; XsdkDepthStencilState ds; xsdk_gpu_depth_stencil_state(&ds, &d); xsdk_gpu_set_depth_stencil(&ds); XsdkRaster r = {}; r.cull = XSDK_CULL_NONE; XsdkRasterState rs; xsdk_gpu_raster_state(&rs, &r); xsdk_gpu_set_raster(&rs); xsdk_gpu_set_scissor(0, 0, g_w, g_h);
        float p[4][4] = {{1, 0, 0, 1}, {1, 0, 0, 1}, {0, 0, 0, 0}, {1, 0, 0, 0}}; xsdk_gpu_set_shaders(&g_vs, &g_ps[0]); xsdk_built_shader_set_literals(&vc_vert); xsdk_built_shader_set_literals(kPs[0]); xsdk_gpu_set_pixel_constants(VC_FRAG_PUSH, &p[0][0], 4);
        float v[6][4] = {}; v[0][0] = 2 / 1280.f; v[0][3] = -1; v[1][1] = -2 / 720.f; v[1][3] = 1; v[3][3] = 1; v[4][3] = 1; v[5][0] = -1.f / g_w; v[5][1] = 1.f / g_h; xsdk_gpu_set_vertex_constants(VC_VERT_PUSH, &v[0][0], 6);
        XsdkSampler sm = {}; sm.mag_filter = sm.min_filter = XSDK_FILTER_LINEAR; sm.mip_filter = XSDK_FILTER_POINT; sm.level_count = 1; sm.address_u = sm.address_v = XSDK_ADDRESS_CLAMP; XsdkSamplerState ss; xsdk_texture_sampler_state(&ss, &sm); xsdk_gpu_set_texture(0, &g_ot->t, &ss); xsdk_gpu_set_vertices(0, at, n * NV); xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, n);
    }
    g_ov.clear();
}
static void ov_quad(Tex *t, const float (*q)[2], float u0, float v0, float u1, float v1, u32 c0, u32 c1) {      // corners: top left, top right, bottom left, bottom right; colours A8R8G8B8, above and below
    if (t != g_ot) { ov_flush(); g_ot = t; } static const u8 o[6] = {0, 1, 2, 2, 1, 3}; for (u8 k : o) { g_ov.push_back(F2U(q[k][0])); g_ov.push_back(F2U(q[k][1])); g_ov.push_back(0); g_ov.push_back(c32(k < 2 ? c0 : c1)); g_ov.push_back(F2U(k & 1 ? u1 : u0)); g_ov.push_back(F2U(k & 2 ? v1 : v0)); }
}
void ov_rect(float x, float y, float w, float h, u32 c0, u32 c1) { float q[4][2] = {{x, y}, {x + w, y}, {x, y + h}, {x + w, y + h}}; ov_quad(&g_white, q, .5f, .5f, .5f, .5f, c0, c1); }
static u32 utf(const char *&p) { u32 c = (u8)*p++; if (c >= 0xe0) c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63), p += 2; else if (c >= 0xc0) c = (c & 31) << 6 | (*p++ & 63); return c; }
static int glyph(u32 c) { static std::unordered_map<u32, int> m; if (m.empty()) for (size_t i = 0; i < sizeof k_g / sizeof *k_g; i++) m[k_g[i].c] = i; auto i = m.find(c); return i == m.end() ? m['?'] : i->second; }
static Tex *button_(u32 k) { Tex &t = g_ownpic[k + 1]; if (!t.ok && !tex_make(t, 42, 42, kIcons[k])) return nullptr; return &t; }
#define BUTTON(c) ((c) - 0xe000 < (u32)BT_N)      // a button among the letters (over.h); it is as high as the line and stands .94 of it wide
float ov_width(const std::string &s, float px) { float w = 0; for (const char *p = s.c_str(); *p;) { u32 c = utf(p); w += BUTTON(c) ? LINE * .94f : k_g[glyph(c)].adv / 16.f; } return w * px / LINE; }
void ov_text(float x, float y, float px, u32 c, const std::string &s, int al, float skew) {
    if (!g_font.ok) { std::vector<u32> o(FW * FH); for (u32 i = 0; i < o.size(); i++) o[i] = (u32)((k_font[i / 2] >> (i & 1 ? 0 : 4) & 15) * 17) << 24 | 0xffffff; if (!tex_make(g_font, FW, FH, o.data())) return; }
    float k = px / LINE; if (al) x -= ov_width(s, px) * (al == 1 ? .5f : 1); for (const char *p = s.c_str(); *p;) { u32 ch = utf(p); if (BUTTON(ch)) { if (Tex *t = button_(ch - 0xe000)) { float z = px * .88f, by = y + px * .08f, q[4][2] = {{x, by}, {x + z, by}, {x, by + z}, {x + z, by + z}}; u32 w = c & 0xffffff ? c | 0xffffff : c; ov_quad(t, q, 0, 0, 1, 1, w, w); } x += px * .94f; continue; }      // in its own colours, but black where the text is a shadow
        auto &g = k_g[glyph(ch)]; float w = g.w * k; float q[4][2] = {{x + skew * px, y}, {x + w + skew * px, y}, {x, y + px}, {x + w, y + px}}; ov_quad(&g_font, q, (float)g.x / FW, (float)g.y / FH, (float)(g.x + g.w) / FW, (float)(g.y + LINE) / FH, c, c); x += g.adv / 16.f * k; }
}
bool ov_pic(u32 id, float x, float y, float w, float h, u32 c) { Tex &t = g_ownpic[id]; if (!t.ok && !ours(t, id, 1, 1)) return false; float q[4][2] = {{x, y}, {x + w, y}, {x, y + h}, {x + w, y + h}}; ov_quad(&t, q, 0, 0, 1, 1, c, c); return true; }
bool ov_raw(u32 id, u32 w, u32 h, const u32 *px) { Tex &t = g_ownpic[id]; if (t.ok && (t.w != w || t.h != h)) { later(t.b); g_tex_bytes -= t.b.size; t.ok = false; } return tex_make(t, w, h, px); }      // under the id for ov_pic
void ov_free(u32 id) { auto i = g_ownpic.find(id); if (i == g_ownpic.end()) return; if (i->second.ok) { later(i->second.b); g_tex_bytes -= i->second.b.size; } g_ownpic.erase(i); }
// A film's pictures: lines one after the other in the chip's own memory, so that whoever makes them writes them there and nothing is copied
#ifdef __XSDK__
static volatile u32 *g_filmpx[64];
#else
static std::vector<u32> g_filmpx[64];
#endif
extern "C" uint32_t *gfx_film_mem(int k, int w, int h) {
    Tex &t = g_ownpic[0x20000 + k];
#ifdef __XSDK__
    if (!NTOK(xsdk_texture_init(&t.t, XSDK_FORMAT_A8R8G8B8, w, h, 1, false))) return nullptr; g_filmpx[k] = xsdk_gpu_alloc((t.t.size_bytes + 65535) & ~65535u); if (!g_filmpx[k]) { g_ownpic.erase(0x20000 + k); return nullptr; } xsdk_texture_attach(&t.t, g_filmpx[k]); t.ok = true; t.w = w; t.h = h; return (uint32_t *)g_filmpx[k];      // apart from the other pictures, to be given back whole
#else
    g_filmpx[k].resize(w * h); t.w = w; t.h = h; return g_filmpx[k].data();
#endif
}
extern "C" void gfx_film_show(int k) {
#ifdef __XSDK__
    Tex &t = g_ownpic[0x20000 + k]; __asm__ volatile("sync"); xsdk_gpu_invalidate(xsdk_gpu_address(g_filmpx[k]), t.t.size_bytes);
#else
    Tex &t = g_ownpic[0x20000 + k]; ov_raw(0x20000 + k, t.w, t.h, g_filmpx[k].data());
#endif
}
extern "C" void gfx_film_free(int n) { 
#ifdef __XSDK__
    for (int k = 0; k < n; k++) { g_ownpic.erase(0x20000 + k); if (g_filmpx[k]) xsdk_gpu_free(g_filmpx[k]); g_filmpx[k] = nullptr; }      // three empty frames have been shown since the last of them
#else
    for (int k = 0; k < n; k++) ov_free(0x20000 + k), g_filmpx[k] = {};
#endif
}
void ov_button(int k, float x, float y, float s) { Tex *t = button_(k); if (!t) return; float q[4][2] = {{x, y}, {x + s, y}, {x, y + s}, {x + s, y + s}}; ov_quad(t, q, 0, 0, 1, 1, ~0u, ~0u); }
static void ov_run() { if (void (*f)() = g_overlay) { g_ot = &g_white; f(); ov_flush(); } }
void ov_frame(void (*f)()) { begin(); g_ot = &g_white; ov_rect(0, 0, 1280, 720, 0xff000000, 0xff000000); f(); ov_flush(); present_(); }      // while the game itself draws nothing
