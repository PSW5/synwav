# FM1_LIVE=<fm1-live 0.6.1> bash strict.sh <package without .fwsc> <output name> <keys before the fight> <ms>
# Three-way: '4500:SEL,4600:SEL^,5300:SEL,5400:SEL^,6200:PLAY,6300:PLAY^'  (put 3000:e0:+1, in front for DEEP)
# Two-way:   '4500:SEL,4600:SEL^,5300:PLAY,5400:PLAY^'.  starvedHalves in the JSON is what counts.
X="${FM1_LIVE:-./fm1-live}"
K="$3"; i=0
for t in 9000 9600 10200 10800 11400 12000 12600 13200 13800 14400 15000 15600 16200 16800; do n=$((i%3)); i=$((i+1)); [ $n = 0 ] && k=A3; [ $n = 1 ] && k=D4; [ $n = 2 ] && k=C5; K="$K,$t:$k@100,$((t+450)):$k^"; done
FM1_STRICT=1 FM1_BENCH_KEYS="$K" FM1_BENCH_JSON=$2.json FM1_BENCH_WAV=$2.raw FM1_BENCH_PANEL=$2.ppm "$X" --fwsc "$1.fwsc" --bench $4 > $2.txt 2>&1
echo $2 $(cat $2.json)
