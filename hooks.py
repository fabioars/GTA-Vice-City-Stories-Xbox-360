# functions of the game replaced by hand (rt/hooks.cpp), by address in the file
HOOKS = {0x360728}      # inflate: the library's own is written in assembly that keeps to no convention
# functions that rt/ wraps: the game's own stays callable as o_<address>
WRAPS = {0x1880e8, 0x1881c8, 0x1882b4, 0x1883a8, 0x188420, 0x188604, 0x1886d0, 0x188924, 0x188b7c, 0x188e14, 0x188e74, 0x188f00, 0x188f8c, 0x188fb8, 0x189004, 0x189050, 0x189140, 0x1892d8, 0x189300, 0x18922c, 0x189270, 0x189354, 0x189410, 0x189464, 0x1894b8, 0x18950c, 0x189560, 0x1895bc, 0x189640, 0x1896a8, 0x1897c0, 0x1898a0, 0x1898f8, 0x189afc, 0x189d9c, 0x189de4, 0x189e2c, 0x189f58, 0x18a080, 0x18a188, 0x189168, 0x1891b8}
# words of the program changed before it is read: offset -> word
WORDS = {0x10bcfc: 0x1220ffe9,      # someone already talking on a mobile phone gets it in hand too
         0x2d0ef4: 0}               # a saved car is not thrown away with its garage
# single instructions written by hand (rt/sixty.cpp has what they call)
LINES = {0x2bbeb8: 'r4=17060864u;',      # the main heap: four megabytes more than the PSP's; the city's pieces get the rest (rt/io.cpp)
         0x1322b4: '+before_signs(c,r29);',      # the game's own signs come next
         0x2030b4: 'r4=r4<g_vbls;',
         0xe1eb8: 'r6=r29;g_ride=1;', 0x10e6d8: 'r5=r16;g_ride=1;', 0x10e800: 'r5=r17;g_ride=1;',
         0x3867c: 'f0=rest_pedal(r30,f0);fcc=f0==f20;',
         0x14be40: 'SF(r29+788u,f12*aim_share());', 0x14be60: 'f28=(float)(s32)F2U(f28)*aim_share();',
         0x2b8178: 'r4=r16;mission_begins();', 0x2b817c: 'r2=0;mission_began(r16);',
         0x21fe9c: 'f12=view_angle(f12+f0);'}
WRAPS |= {0x13170c, 0x1332c0, 0x2da16c, 0x2bf6fc, 0x2d7dfc, 0x241338, 0x276664, 0x2b1fcc, 0x650ac, 0x2b113c, 0x2b1cc4, 0x2f9788, 0x2f9854, 0x1f256c, 0x16f874, 0x16f884, 0x1367a4, 0x219b40}
WRAPS |= {0x142158, 0x141930, 0x205b2c, 0x205cf4, 0x33d1bc, 0x33d2d8, 0x8453c, 0x308138, 0x3081b0, 0xca58, 0x7b14c, 0x2e8930, 0x2939d4, 0x292658, 0x1434c4, 0x21e5a4, 0x130b9c, 0x130f28, 0x187448, 0x1464f0, 0x1213f8}      # rt/coop.cpp
WRAPS |= {0x33b78, 0x9f2e4, 0x1d5200, 0x1ea908, 0x1f9bc4, 0x16584c, 0x257780, 0x316130, 0x17cdf4, 0x1de748, 0x22e31c, 0x31db4c, 0x15d854, 0x17d470, 0x1c32b8, 0xe7674}      # coopgen.py
WRAPS |= {0x2b5448}      # big words of the game
