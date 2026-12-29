#pragma once
#include "rt.h"
#include <tuple>
template <class R, class... P, class... A> R ask_(R (*f)(Ctx *, u32, P...), Ctx *c, u32 sp, A... a) { std::tuple<P...> t{}; [&]<size_t... I>(std::index_sequence<I...>, auto &&v) { ((std::get<I>(t) = std::get<I>(v)), ...); }(std::index_sequence_for<A...>{}, std::make_tuple(a...)); return std::apply([&](P... p) { return f(c, sp, p...); }, t); }
enum { MARK = 16 };      // the picture of the player's own mark
extern bool g_route; void route_frame(Ctx *c, u32 sp);
struct Aim { float x, y, z; u32 col; int kind; u32 at; }; extern Aim g_aim[2];      // in a match: where each of them is wanted
