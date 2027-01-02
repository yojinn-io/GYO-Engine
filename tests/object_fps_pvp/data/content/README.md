# The tests' own characters, weapons, items, loot tables, expeditions, sounds, controls, monsters and props

The game's World and Client tests play the shipped content (`assets/object_fps_pvp`) with these files in place of the
shipped ones of the same names (`tests/object_fps_pvp/CMakeLists.txt` lays it out in the build directory). The tests count
on the values here; the shipped ones are their authors' to change.

The lists (`weapons.json`, `items.json`, `loot.json`) and the scenes stay the shipped ones. So a shipped scene that puts
more rounds in a gun, or more in a stack, than the weapon or the item here takes does not read in the tests, though it does
in the game: raise `capacity` (`weapons/*/weapon.json`) or `stack` (`items/*/item.json`) here, and the numbers of the tests
that count on it.

A character's file of a new version is written here too: it is refused otherwise, as the shipped one is.

`expeditions/` is whole, its list (`expeditions.json`) too: which ones ship, which comes first, their legs and where they end
are their authors' to change, and many tests go from the safehouse to the extraction map and back. A shipped expedition that
is added is not played by the tests; that every shipped one reads is checked on the shipped content (`ExpeditionTests.cpp`).
The maps they name are the shipped ones, so a map that goes, goes from here too.

`spawns/hooded_spirit.json` gives the shipped scene's monster no brain: a test in that arena that is not about monsters is
not to be hunted in the middle of it. What the shipped one does is checked on the shipped content itself (`PVP_SHIPPED_ROOT`).

`items/bandage`, `items/swift_tonic` and `characters/hooded_spirit` do nothing here: they name no effect, so that a test may
write a list of effects of its own. The items used and the blows that give effects are the tests' own (in their code).

`audio/sfx.json` and `controls/controls.json` are whole: a member their readers gain is written here as well. The logic tests
read them where they are.

`props/models/crate.fbx` and `table.fbx` are the placeholders as first made: the tests count on the space they take up.

A change to the shipped files or to these is laid out by a build: build before running the tests.
