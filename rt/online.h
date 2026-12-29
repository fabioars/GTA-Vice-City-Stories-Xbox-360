// System Link over the internet, with no server between: one console opens a room and has a code, the others type it (online.cpp).
#pragma once
#include "rt.h"
#include <string>
enum { NET_OFF, NET_LOOK, NET_OPEN, NET_CALL, NET_IN, NET_BAD };      // nothing; finding out how this console is seen; a room is open; calling a room; in it; no internet
struct Net_ { int st = 0; bool host = false; int port = 0; std::string code; int seen = 0; u32 since = 0, rtt = 0; };      // port: 0 not known, 1 the router lets anyone in, 2 it may not
void online_host(); bool online_join(const std::string &code); bool online_add(const std::string &code); void online_stop(); Net_ online_state(); bool online_code(const std::string &c);
// for adhoc.cpp, which holds the socket; all of them with its lock held
struct sockaddr_in; int online_mode(); void online_send(const u8 *to, const u8 *p, u32 n); int online_take(const u8 *p, int n, const sockaddr_in &a, const u8 **in, int *len); void online_step(u32 t); u32 online_wait();
// and by it
int wire(); void wire_send(const void *p, u32 n, const sockaddr_in &a); const u8 *wire_mac(); void wire_lock(bool on); bool wire_start(); int wire_port();
