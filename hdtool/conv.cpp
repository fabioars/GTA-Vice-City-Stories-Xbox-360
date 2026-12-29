// HD textures: KTX2 (UASTC) -> DXT1/DXT5 levels in one file. conv <list: path cap> <out.dat> <out.idx>
#include "basisu_transcoder.h"
#include <cstdio>
#include <vector>
#include <string>
#include <cstring>
#include <thread>
#include <atomic>
#include <mutex>
using namespace basist; typedef unsigned u32;
int main(int c, char **v) {
    basisu_transcoder_init(); FILE *l = fopen(v[1], "r"), *o = fopen(v[2], "wb"), *x = fopen(v[3], "w"); char p[1024]; int cap; std::vector<std::pair<std::string, int>> L; while (fscanf(l, "%1000[^\t]\t%d\n", p, &cap) == 2) L.push_back({p, cap});
    struct R { u32 w = 0, h = 0, f = 0, n = 0; std::vector<unsigned char> d; }; size_t at = 0, B = 256; 
    for (size_t s = 0; s < L.size(); s += B) { std::vector<R> r(std::min(B, L.size() - s)); std::atomic<size_t> nx{0};
        auto job = [&] { for (size_t i; (i = nx++) < r.size();) { auto &q = L[s + i]; FILE *f = fopen(q.first.c_str(), "rb"); if (!f) continue; fseek(f, 0, 2); std::vector<unsigned char> b(ftell(f)); rewind(f); fread(b.data(), 1, b.size(), f); fclose(f); ktx2_transcoder_state st; st.clear(); ktx2_transcoder k; if (!k.init(b.data(), b.size()) || !k.start_transcoding()) { fprintf(stderr, "cannot read %s\n", q.first.c_str()); continue; }
            u32 W = k.get_width(), H = k.get_height(), n = k.get_levels(), a = 0; while (a + 1 < n && std::max(W >> a, H >> a) > (u32)q.second) a++; R &z = r[i]; z.w = W >> a; z.h = H >> a; bool pot = !(z.w & (z.w - 1)) && !(z.h & (z.h - 1)); z.f = 0; if (k.get_has_alpha()) { std::vector<unsigned char> t((size_t)z.w * z.h * 4); if (k.transcode_image_level(a, 0, 0, t.data(), z.w * z.h, transcoder_texture_format::cTFRGBA32, 0, 0, 0, -1, -1, &st)) for (size_t e = 3; e < t.size(); e += 4) if (t[e] < 248) { z.f = 1; break; } } auto tf = z.f ? transcoder_texture_format::cTFBC3_RGBA : transcoder_texture_format::cTFBC1_RGB; u32 bs = z.f ? 16 : 8;
            for (u32 m = a; m < (pot ? n : a + 1); m++) { ktx2_image_level_info li; k.get_image_level_info(li, m, 0, 0); std::vector<unsigned char> t(li.m_total_blocks * bs); if (!k.transcode_image_level(m, 0, 0, t.data(), li.m_total_blocks, tf, 0, 0, 0, -1, -1, &st)) { fprintf(stderr, "bad %s\n", q.first.c_str()); break; } z.d.insert(z.d.end(), t.begin(), t.end()); z.n++; } } };
        std::thread t1(job), t2(job); t1.join(); t2.join();
        for (auto &z : r) { for (size_t i = 0; i + 1 < z.d.size(); i += 2) std::swap(z.d[i], z.d[i + 1]); fprintf(x, "%u %u %u %u %zu %zu\n", z.w, z.h, z.f, z.n, at, z.d.size()); fwrite(z.d.data(), 1, z.d.size(), o); at += z.d.size(); u32 pad = -at & 2047; static char zero[2048]; fwrite(zero, 1, pad, o); at += pad; } }
    fclose(o); fclose(x); }
