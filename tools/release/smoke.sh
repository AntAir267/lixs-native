#!/bin/sh
# The packager's smoke test: the scripted route (menus, a new game, the intro, the first stunt, free roam) with the
# program the setup built. SMOKE_BIN: that program; GAME: the game's files.
cd "$(dirname "$0")/../.." || exit 1
want=3213539 before=7826722
O=work/smoke; rm -rf $O; mkdir -p $O/route/user
fail() { tail -5 $O/route/stdout.txt; echo "smoke: FAILED: $1"; exit 1; }
printf '#!/bin/sh\nexec "%s" --game "%s" "$@"\n' "$SMOKE_BIN" "$GAME" > $O/lixs; chmod +x $O/lixs
SDL_VIDEODRIVER=offscreen ROUTE_TIMEOUT=${ROUTE_TIMEOUT:-600} sh tools/route1.sh $O/lixs $O/route
[ "$(tail -n1 $O/route/stdout.txt)" = "exit 0" ] || fail "the game stopped or hung"
! grep -qE 'FATAL|the turn is stuck' $O/route/stdout.txt || fail "an error in its log"
set -- $(awk '$1==3500||$1==4200{print $2}' $O/route/hash.txt)
[ $# = 2 ] || fail "no counts for frames 3500 and 4200"
[ $(($2 - $1)) = $want ] || fail "runtime calls from frame 3500 to 4200: $(($2 - $1)) (want $want)"
d=$(($1 - before)); [ ${d#-} -le 1000 ] || fail "runtime calls up to frame 3500: $1 (want about $before)"
! cmp -s $O/route/f3500.png $O/route/f4190.png || fail "the same picture at frames 3500 and 4190"
echo "smoke: ok ($1 calls up to frame 3500, then $want)"
