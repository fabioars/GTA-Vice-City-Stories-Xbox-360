// The game's script commands from the port (story.cpp).
#pragma once
#include "rt.h"
#include <initializer_list>
struct Arg { bool f = false; u32 i = 0; float v = 0; const char *s = nullptr; Arg(int n) : i(n) {} Arg(u32 n) : i(n) {} Arg(bool b) : i(b) {} Arg(float x) : f(true), v(x) {} Arg(double x) : f(true), v((float)x) {} Arg(const char *t) : s(t) {} };
extern s32 sc_out[8]; u32 sc(Ctx *c, u32 sp, u32 op, std::initializer_list<Arg> in, int out = 0);      // the condition it leaves
// a function of the game's with the arguments it really takes: the rest, registers the recompiler could not rule out, are nothing
#include <tuple>
template <class R, class... P, class... A> R ask(R (*f)(Ctx *, u32, P...), Ctx *c, u32 sp, A... a) { std::tuple<P...> t{}; [&]<size_t... I>(std::index_sequence<I...>, auto &&v) { ((std::get<I>(t) = std::get<I>(v)), ...); }(std::index_sequence_for<A...>{}, std::make_tuple(a...)); return std::apply([&](P... p) { return f(c, sp, p...); }, t); }
