ARCH?=host
ifeq ($(ARCH),ppc)
CC=powerpc-linux-gnu-gcc
CXX=powerpc-linux-gnu-g++
AF=-mcpu=7450 -m32 -static
else
CC=gcc
CXX=g++
AF=-fno-pie
LF=-no-pie -rdynamic
endif
O=build-$(ARCH)
F=$(X) -O1 -g0 -w -fno-strict-aliasing -fwrapv -ffp-contract=off -fno-math-errno -fno-delete-null-pointer-checks $(AF) -Irt -Igen
GAME=$(patsubst gen/%.c,$O/%.o,$(wildcard gen/code_*.c)) $O/table.o
RT?=rt online room route shade coop two adhoc story pads letters hooks sixty lamps menu keys save intro kernel io util linux gx mock snd sas
AT3=$O/film_fast.o $O/film_plm.o $(patsubst rt/at3/%.cpp,$O/at3_%.o,$(wildcard rt/at3/*.cpp))
$O/vcs: $(GAME) $(patsubst %,$O/%.o,$(RT)) $O/stubs.o $(AT3) build-twin/twin.o
	$(CXX) $(AF) $(LF) -o $@ $^ $(LIBS) -lOSMesa -lpthread -lm
$O/%.o: gen/%.c rt/guest.h
	@mkdir -p $O; $(CC) $F -c $< -o $@
$O/%.o: x360/%.cpp rt/guest.h rt/rt.h x360/default_shaders.h
	@mkdir -p $O; $(CXX) -std=c++20 -g $F -fpermissive -Iinc -Ix360 -c $< -o $@
$O/%.o: rt/%.cpp rt/guest.h rt/rt.h
	@mkdir -p $O; $(CXX) -std=c++20 -g $F -fpermissive -Iinc -Ix360 -c $< -o $@
$O/stubs.o: gen/stubs.cpp rt/rt.h
	$(CXX) -std=c++20 $F -fpermissive -c $< -o $@
gen/stubs.cpp: $(wildcard rt/*.cpp) nids.py gen/imports.txt
	python3 nids.py
$O/film_%.o: rt/film/%.c rt/film/pl_mpeg.h
	@mkdir -p $O; $(CC) -O2 -w $(AF) -Irt/film -c $< -o $@
$O/at3_%.o: rt/at3/%.cpp
	$(CXX) -std=c++20 -O2 -w $(AF) -Irt/at3 -c $< -o $@
RTT=$(patsubst mock,trace,$(RT))
$O/vcst: $(GAME) $(patsubst %,$O/%.o,$(RTT)) $O/stubs.o $(AT3) build-ppc-twin/twin.o
	$(CXX) $(AF) $(LF) -o $@ $^ -lpthread -lm
$O/replay: x360/replay.cpp $O/mock.o
	$(CXX) -std=c++20 -g $F -fpermissive -Iinc -Ix360 -o $@ $^ $(LF) -lOSMesa -lm -lpthread
$O/gx.o: x360/hd.inc x360/glass.inc x360/over.inc x360/icons.h
