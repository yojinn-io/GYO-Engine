#!/bin/zsh
# Starts the boss hall trial in the way in: start.sh [the game's own arguments]. Its files stay beside it.
set -eu
here=${0:A:h}
mkdir -p $here/places
print -r -- "{\"schema\": \"gyo.play_request\", \"version\": 1, \"map\": \"boss_hall\", \"at\": [24, 0, 4], \"yaw\": 0, \"answer\": \"$here/places/answer.json\"}" > $here/places/request.json
exec $here/gyo_boss_hall_play --play $here/places/request.json --verbose "$@"
