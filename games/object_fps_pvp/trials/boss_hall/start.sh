#!/bin/zsh
# Starts the boss hall trial in the way in: start.sh <35 or 45, the hall's metres across> [the game's own arguments]. Its
# files stay beside it.
set -eu
here=${0:A:h}
(( $# )) || set -- 35
case $1 in
35) z=15.95 ;;
45) z=10.95 ;;
*) echo "start.sh 35, or start.sh 45"; exit 2 ;;
esac
mkdir -p $here/places
print -r -- "{\"schema\": \"gyo.play_request\", \"version\": 1, \"map\": \"boss_hall_$1\", \"at\": [32, 0, $z], \"yaw\": 0, \"answer\": \"$here/places/answer.json\"}" > $here/places/request.json
shift
exec $here/gyo_boss_hall_play --play $here/places/request.json --verbose "$@"
