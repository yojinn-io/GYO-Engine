#!/bin/zsh
# The trial's pictures on this Mac, off screen. Only while this card has the Mac (the main session's queue).
#   run_mac.sh build      the program and the content it plays; downloads nothing: the sources of another worktree's build
#   run_mac.sh play <n>   the copy a player walks in, in build/target/trial-boss-hall-<n>; opens no window
#   run_mac.sh pictures   the trial's pictures, as png
#   run_mac.sh played     from the start screen through both halls, without a window
#   run_mac.sh walked     through the rooms and round the hall by the keys alone, in both sizes
#   run_mac.sh tall       how high the doll is, lying and awake
#   run_mac.sh time       the frames' times; only while nothing else runs
# WORK: where everything goes that is no source. DEPS: a build directory's _deps. DOLL: the folder of the doll's files.
set -eu
D=${0:A:h}; W=${D:h:h:h:h}; : ${WORK:?} ${DEPS:?} ${DOLL:?}; cd $W
source ~/.zshrc > /dev/null 2>&1 || true
B=$W/build/target/_build/trial-mac; T=tests/object_fps_pvp/CMakeLists.txt
export CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-6} CCACHE_BASEDIR=$W CCACHE_NOHASHDIR=true
STAGE=$WORK/stage
run() {  # the case, the log's name
  SDL_AUDIO_DRIVER=dummy SHOT_OUT=$WORK/out SHOT_CONTENT=$STAGE/bin/assets/object_fps_pvp \
    $B/tests/object_fps_pvp/gyo_boss_hall_trial "--test-case=$1" > $WORK/$2.log 2>&1 && echo "$2 ok" || { echo "$2 failed"; grep -E "ERROR|FATAL|error" -A4 $WORK/$2.log | head -30; return 1; }
}
case $1 in
build)
  [[ -z $(git status --porcelain -- $T) ]] || { echo "$T is changed"; exit 2; }
  mkdir -p $WORK/out
  python3 -B $D/make.py tests/object_fps_pvp/client/ClientTests.cpp $WORK/shot.cpp
  python3 -B $D/make_play.py games/object_fps_pvp/src/client_main.cpp $WORK/play.cpp
  c++ -std=c++20 -O2 $D/heap_main.cpp -o $WORK/heap
  for which in 0 1; do $WORK/heap $which > $WORK/boxes_$which.txt; done
  python3 -B $D/make_content.py assets/object_fps_pvp $WORK/assets/object_fps_pvp $DOLL $WORK/boxes_*.txt
  trap 'git -C '$W' checkout -q -- '$T EXIT
  ls -d $DEPS/*-src > /dev/null  # before the file is changed: zsh leaves without the trap when a pattern finds nothing
  cat >> $T <<C
# The look trial's, never committed (games/object_fps_pvp/trials/boss_hall/run_mac.sh puts it in and takes it out).
add_executable(gyo_boss_hall_trial EXCLUDE_FROM_ALL world/TestMain.cpp $WORK/shot.cpp)
target_include_directories(gyo_boss_hall_trial PRIVATE "\${CMAKE_CURRENT_SOURCE_DIR}/world" "\${CMAKE_CURRENT_SOURCE_DIR}/client" "\${GYO_REPOSITORY_ROOT}/plugins/sdl_gpu/src" "\${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/src")
target_link_libraries(gyo_boss_hall_trial PRIVATE \${object_fps_pvp_client} GYO::PortalView GYO::Threads GYO::RenderWorld GYO::BootLogo GYO::Timeline GYO::WorldTimeline gyo_test_loopback_listener GYO::SDLGPU GYO::SDLWindow doctest::doctest)
gyo_product_units(gyo_boss_hall_trial MODULES physics_3d render_world world_render camera_render sprite_render mesh_render visibility portal portal_view world_picking world_ui ui_render world_timeline world_performance_overlay performance_overlay_render)
add_dependencies(gyo_boss_hall_trial gyo_object_fps_pvp_tested_content)
target_compile_definitions(gyo_boss_hall_trial PRIVATE PVP_CONTENT_ROOT="$STAGE/bin/assets/object_fps_pvp" PVP_SHIPPED_ROOT="$STAGE/bin/assets/object_fps_pvp" PVP_TEST_DATA_DIR="\${CMAKE_CURRENT_SOURCE_DIR}/data")
# The same program as the product's main (games/object_fps_pvp/CMakeLists.txt), from the trial's copy of its source.
add_executable(gyo_boss_hall_play EXCLUDE_FROM_ALL $WORK/play.cpp)
target_compile_features(gyo_boss_hall_play PRIVATE cxx_std_20)
gyo_use_game_config(gyo_boss_hall_play object_fps_pvp)
target_include_directories(gyo_boss_hall_play PRIVATE "\${GYO_REPOSITORY_ROOT}/games/object_fps_pvp/src")
target_link_libraries(gyo_boss_hall_play PRIVATE \${object_fps_pvp_client} GYO::OS GYO::Threads GYO::MeshRender)
gyo_product_units(gyo_boss_hall_play MODULES physics_3d render_world world_render camera_render sprite_render mesh_render visibility portal portal_view world_picking world_ui ui_render world_timeline world_performance_overlay performance_overlay_render PLUGINS sdl_window sdl_audio sdl_gpu)
C
  CC=$HOME/Code/Runtime/Builder/ccache-4.14.4/ccache
  sources=(); for d in $DEPS/*-src; do n=${${d:t}%-src}; sources+=(-DFETCHCONTENT_SOURCE_DIR_${(U)n}=$d); done
  cmake --preset test -B $B -DCMAKE_CXX_FLAGS=-Wshadow -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DCMAKE_{C,CXX,OBJC,OBJCXX}_COMPILER_LAUNCHER=$CC $sources > $WORK/configure.log 2>&1 || { tail -30 $WORK/configure.log; exit 3; }
  echo "configured $(date +%T)"
  nice -n 10 cmake --build $B --parallel ${JOBS:-6} --target gyo_boss_hall_trial gyo_boss_hall_play > $WORK/build.log 2>&1 || { grep -E "error" -A6 $WORK/build.log | head -60; exit 4; }
  echo "built $(date +%T)"
  tools=($(grep -o "\"$B/[^\"]*\"" $B/content/object_fps_pvp/processors.json | tr -d '"' | sed "s#$B/##" | grep -v '^host-tools/' | grep -v '\.[a-z]*$' | sort -u))
  (( ${#tools} == 0 )) || nice -n 10 cmake --build $B --parallel ${JOBS:-6} --target $tools >> $WORK/build.log 2>&1 || { tail -5 $WORK/build.log; exit 4; }
  python3 -B build/assemble_runtime.py --product object_fps_pvp --assets $WORK/assets/object_fps_pvp --processors $B/content/object_fps_pvp/processors.json \
    --cache $WORK/cache --stage $STAGE --report $WORK/report.json > $WORK/stage.log 2>&1 || { tail -5 $WORK/stage.log; exit 5; }
  echo "staged $(date +%T)" ;;
play)
  COPY=$W/build/target/trial-boss-hall-${2:?}
  [[ ! -e $COPY ]] || { echo "$COPY is there already"; exit 2; }
  mkdir -p $COPY/places
  cp $B/tests/object_fps_pvp/gyo_boss_hall_play $COPY/; cp -R $STAGE/bin/assets $COPY/assets
  : > $COPY/portable  # its settings and saves stay beside it
  cp $D/play_settings.json $COPY/settings.json; cp $D/start.sh $D/PLAY.zh-Hant.md $COPY/
  echo "the copy: $COPY" ;;
pictures)
  rm -rf $WORK/out $WORK/png; mkdir -p $WORK/out
  run "boss hall: walked*" walked & walked=$!
  run "boss hall: pictures" pictures & pictures=$!
  wait $walked; wait $pictures; grep -ohE "WALK .*" $WORK/walked.log; grep -oE "boss_hall.*" $WORK/pictures.log
  mkdir -p $WORK/png
  for one in $WORK/out/*.ppm; do python3 -B $D/sheet.py $WORK/png/${one:t:r}.png 1 $one & done; wait ;;
played)
  run "boss hall: played" played; grep -oE "PLAYED .*" $WORK/played.log ;;
tall)
  mkdir -p $WORK/out; run "boss hall: tall" tall; grep -oE "TALL .*" $WORK/tall.log ;;
walked)
  run "boss hall: walked*" walked; grep -oE "WALK .*" $WORK/walked.log ;;
time) run "boss hall: time" time; grep -oE "(TIME|device) .*" $WORK/time.log ;;
*) echo "build, play, pictures, played, walked, tall or time"; exit 2 ;;
esac
