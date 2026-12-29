# mk.sh: the host's program, with its twin
for i in rt/match.inc rt/match.h rt/skins.inc rt/coop.inc; do [ $i -nt rt/coop.cpp ] && touch rt/coop.cpp; done; for i in rt/match_ui.inc rt/online_ui.inc rt/room_names.inc rt/match.h rt/words.inc rt/words2.inc rt/words3.inc; do [ $i -nt rt/menu.cpp ] && touch rt/menu.cpp; done; [ rt/match.h -nt rt/linux.cpp ] && touch rt/linux.cpp
F="-O1 -g0 -w -fno-strict-aliasing -fwrapv -ffp-contract=off -fno-math-errno -fno-delete-null-pointer-checks -fno-pie"
bash twin.sh build-twin gcc g++ ld objcopy nm "$F" 2>&1 | grep -E "error|undefined"; make -j2 2>&1 | grep -E " error|undefined|multiple"
