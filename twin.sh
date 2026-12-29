# twin.sh out cc cxx ld objcopy nm "flags" : the second program as one object, every name of its own with b_ in front
set -e
O=$1; CC=$2; CXX=$3; LD=$4; OC=$5; NM=$6; F=$7; J=${8:-2}; python3 twin.py; mkdir -p $O
{ for f in gen2/*.c; do echo "$O/$(basename $f .c).o:$f:$CC -Irt2 -Igen2"; done; for f in rt2/*.cpp gen2/stubs.cpp; do echo "$O/$(basename $f .cpp).o:$f:$CXX -std=c++20 -fpermissive -Irt2 -Igen2 -Iinc -Ix360 -idirafter rt"; done; } > $O/list
export F; hn=$(cat rt2/*.h rt2/*.inc gen2/code.h | md5sum | cut -c1-12); [ "$(cat $O/stamp 2>/dev/null)" = "$hn$F" ] || rm -f $O/*.o; echo -n "$hn$F" > $O/stamp
xargs -P $J -d '\n' -I{} sh -c 'l="{}"; o=${l%%:*}; r=${l#*:}; s=${r%%:*}; c=${r#*:}; [ $o -nt $s ] || $c $F -DTWIN -c $s -o $o || exit 255' < $O/list
# (the inline ones too: the two programs' must not be taken for one another)
$LD -r --force-group-allocation -o $O/twin1.o $(cut -d: -f1 $O/list)
$NM --defined-only -g $O/twin1.o | awk '{print $3" b_"$3}' > $O/names
$OC --redefine-syms=$O/names $O/twin1.o $O/twin.o; ls -la $O/twin.o
