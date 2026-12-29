# GTA: Vice City Stories (PSP, ULUS10160) recompiled for the Xbox 360, built with xsdk:
#   cmake -DCMAKE_TOOLCHAIN_FILE=<xsdk>/cmake/xsdk.cmake -B build360 && cmake --build build360
cmake_minimum_required(VERSION 3.25)
project(default C CXX)
file(GLOB GAME gen/code_*.c)
file(GLOB AT3 rt/at3/*.cpp)
add_executable(default ${GAME} gen/table.c gen/stubs.cpp ${AT3} rt/rt.cpp rt/hooks.cpp rt/sixty.cpp rt/lamps.cpp rt/menu.cpp rt/two.cpp rt/coop.cpp rt/shade.cpp rt/route.cpp rt/room.cpp rt/online.cpp rt/adhoc.cpp rt/story.cpp rt/pads.cpp rt/letters.cpp rt/keys.cpp rt/save.cpp rt/intro.cpp rt/film/fast.c rt/film/plm.c rt/kernel.cpp rt/io.cpp rt/util.cpp rt/snd.cpp rt/sas.cpp x360/gx.cpp x360/xbox.cpp x360/xdbf.c build360-twin/twin.o)
set_source_files_properties(build360-twin/twin.o PROPERTIES EXTERNAL_OBJECT TRUE)      # twin.sh makes it
set_target_properties(default PROPERTIES CXX_STANDARD 20 CXX_EXTENSIONS ON C_STANDARD 17 C_EXTENSIONS ON)
target_include_directories(default PRIVATE rt gen x360 rt/at3 rt/film)
target_compile_options(default PRIVATE -O2 -w -fno-strict-aliasing -fwrapv -ffp-contract=off -fno-math-errno -fno-delete-null-pointer-checks
	$<$<COMPILE_LANGUAGE:CXX>:-fpermissive -fno-exceptions -fno-rtti>)
xsdk_add_xex(default TITLE_ID 0x56435360 NAME "Grand Theft Auto: Vice City Stories")
