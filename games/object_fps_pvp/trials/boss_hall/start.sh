#!/bin/zsh
# Starts the boss hall trial in the way in: start.sh <45 or 56, the hall's metres across> [the game's own arguments]. Its
# files stay beside it.
set -eu
here=${0:A:h}
case ${1:-} in
45) z=11.1 ;;
56) z=5.6 ;;
*) echo "start.sh 45, or start.sh 56"; exit 2 ;;
esac
mkdir -p $here/places
print -r -- "{\"schema\": \"gyo.play_request\", \"version\": 1, \"map\": \"boss_hall_$1\", \"at\": [54, 0, $z], \"yaw\": -1.5707963, \"answer\": \"$here/places/answer.json\"}" > $here/places/request.json
shift
exec $here/gyo_boss_hall_play --play $here/places/request.json --verbose "$@"
