#!/bin/bash
# Tests ov5647-camera-load with stand-in commands: no root, no real driver.
cd "$(dirname "$0")"; T=$(mktemp -d); mkdir $T/bin; export OV_STATE=$T/s OV_DIR=$T/lib OV_WINDOW=2 LOG=$T/log
for c in modprobe insmod; do printf '#!/bin/sh\necho %s "$@" >> $LOG\n[ "$FAIL" != %s ]\n' $c $c > $T/bin/$c; done
printf '#!/bin/sh\n[ -n "$LOADED" ] && echo "vin_v4l2 1 0"; true\n' > $T/bin/lsmod
printf '#!/bin/sh\necho sysctl "$@" >> $LOG; [ "$1" = -n ] && echo 0; true\n' > $T/bin/sysctl
chmod +x $T/bin/*; export PATH=$T/bin:$PATH; bad=0
ck() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2' want '$3'"; bad=1; fi; }
loads() { grep -c "^insmod" $LOG 2>/dev/null || true; }
crash() { setsid sh ./ov5647-camera-load > $T/out & p=$!; sleep .8; kill -9 -- -$p; wait $p 2>/dev/null; }
: > $LOG; sh ./ov5647-camera-load > $T/out; ck "normal start loads once" "$(loads)" 1; ck "count cleared" "$(cat $T/s/attempts)" 0; ck "panic setting restored" "$(tail -1 $LOG)" "sysctl -q -w kernel.panic=0"
: > $LOG; crash; ck "crash 1 counted" "$(cat $T/s/attempts)" 1; crash; ck "crash 2 counted" "$(cat $T/s/attempts)" 2
: > $LOG; sh ./ov5647-camera-load > $T/out; ck "third start leaves driver alone" "$(wc -l < $LOG)" 0; ck "and says so" "$(grep -c 'NOT loaded' $T/out)" 1
echo 1 > $T/s/attempts; : > $LOG; sh ./ov5647-camera-load > $T/out; ck "good start after one crash resets" "$(cat $T/s/attempts)" 0
sh ./ov5647-camera-load > $T/out & p=$!; sleep .8; kill -TERM $p; wait $p; ck "normal shutdown is not a crash" "$(cat $T/s/attempts)" 0
: > $LOG; LOADED=1 sh ./ov5647-camera-load > $T/out; ck "already loaded: does nothing" "$(wc -l < $LOG)" 0
FAIL=insmod sh ./ov5647-camera-load > $T/out; ck "failed load reported" "$?" 1
echo junk > $T/s/attempts; sh ./ov5647-camera-load > /dev/null; ck "damaged count file" "$(cat $T/s/attempts)" 0
mkdir -p $T/lib; touch $T/lib/vin_v4l2.ko; : > $LOG; sh ./ov5647-camera-load > $T/out; ck "added framework: loads all four" "$(grep -o "[a-z0-9_]*\.ko" $LOG | tr "\n" " ")" "a733_cam0_dt.ko vin_io.ko ov5647_mipi.ko vin_v4l2.ko "; rm $T/lib/vin_v4l2.ko
rm -r $T/s; ln -s /proc $T/s; : > $LOG; sh ./ov5647-camera-load > $T/out 2>&1; ck "unwritable count: does not load" "$(loads)" 0
rm -r $T; exit $bad
