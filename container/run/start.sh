#!/bin/bash
# Runs /game/onlink on a screen of its own for at most $1 seconds. Leaves pictures of
# the whole screen, the log, the output and the exit code in /out. No exit code
# means that the program still ran at the end.
set -u
limit=$1

# SDL opens the screen once to try it. Without -noreset the server starts anew after
# that, and half of the programs come too early for the second time.
Xvfb :1 -screen 0 1280x1024x24 -nolisten tcp -noreset > /tmp/xvfb 2>&1 &
export DISPLAY=:1
for _ in {1..100}; do
	[ -S /tmp/.X11-unix/X1 ] && break
	sleep 0.1
done
[ -S /tmp/.X11-unix/X1 ] || { echo "the screen does not start"; cat /tmp/xvfb; exit 1; }

picture() { import -window root "/out/picture-$1.png"; }

cd /game || exit 1
SECONDS=0
./onlink --windowed > /out/output 2>&1 &
program=$!

wait_until() {
	while [ "$SECONDS" -lt "$1" ] && kill -0 "$program" 2> /dev/null; do sleep 0.2; done
	kill -0 "$program" 2> /dev/null
}

last=$((limit > 2 ? limit - 2 : 0))
for at in 10 20 40; do
	[ "$at" -lt "$last" ] && wait_until "$at" && picture "0$at"
done
wait_until "$last" && picture end
wait_until "$limit"

if kill -0 "$program" 2> /dev/null; then
	kill -TERM "$program" # SDL makes this a wish to close the window
	for _ in {1..25}; do kill -0 "$program" 2> /dev/null && sleep 0.2; done
	kill -KILL "$program" 2> /dev/null
	wait "$program" 2> /dev/null
else
	wait "$program" 2> /dev/null
	echo $? > /out/exit-code
fi
[ -f "$HOME/.onlink/log" ] && cp "$HOME/.onlink/log" /out/log
exit 0
