#pragma once

// SDL's log, written through the Engine's (engine/base/Log.hpp), for the adapters of the sdl* Plugins
// (docs/architecture/target/v2/sdl.zh-Hant.md, SDL's global state). In GYO's words: no SDL type here (SDL-1).

namespace GYO::Plugins::SDL {

// From now on SDL's log lines (its GPU validation and its failed assertions among them) go to Base::Log, category
// "sdl.<SDL's category>", instead of SDL's own output. Each adapter calls it before its first call of SDL, so that no
// line is missed whichever adapter starts first; calling it again changes nothing. An output function somebody else
// gave SDL is left in place.
//
// SDL calls it from any of its threads and holds its own lock meanwhile, so the installed LogHandler must not call SDL,
// and what the handler writes to must outlive the devices and windows SDL runs for the program.
void ForwardSDLLog() noexcept;

} // namespace GYO::Plugins::SDL
