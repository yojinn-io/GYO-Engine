# The tests' own weapons, items, loot tables, sounds, controls and monsters

The game's World and Client tests play the shipped content (`assets/object_fps_pvp`) with these files in place of the
shipped ones of the same names (`tests/object_fps_pvp/CMakeLists.txt` lays it out in the build directory). The tests count
on the values here; the shipped ones are their authors' to change.

The lists (`weapons.json`, `items.json`, `loot.json`) and the scenes stay the shipped ones. So a shipped scene that puts
more rounds in a gun, or more in a stack, than the weapon or the item here takes does not read in the tests, though it does
in the game: raise `capacity` (`weapons/*/weapon.json`) or `stack` (`items/*/item.json`) here, and the numbers of the tests
that count on it.

`spawns/hooded_spirit.json` gives the shipped scene's monster no brain: a test in that arena that is not about monsters is
not to be hunted in the middle of it. What the shipped one does is checked on the shipped content itself (`PVP_SHIPPED_ROOT`).

`items/bandage`, `items/swift_tonic` and `characters/hooded_spirit` do nothing here: they name no effect, so that a test may
write a list of effects of its own. The items used and the blows that give effects are the tests' own (in their code).

`audio/sfx.json` and `controls/controls.json` are whole: a member their readers gain is written here as well. The logic tests
read them where they are.

A change to the shipped files or to these is laid out by a build: build before running the tests.
