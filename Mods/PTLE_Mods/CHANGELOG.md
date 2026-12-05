# Gizmod Changelog

## v0.3.1

Additions :

- If an incompatible mod is present, Gizmod will now show the version the problematic mod was built for.
- A mod's system now **must** match the file name, minus the extension. This was a warning prior to this patch. Now it is enforced to ensure no conflict.

Fixes :

- `MAKE_THISCALL_WRAPPER` utility clobbered the EDI register, that I initially chose arbitrarily, and turns out, actually matters in Windows's 32-bits ABI, cause its contents are supposed to persist past calls. We now bypass registers entirely.

## v0.3.0

Additions :

- Heroic skills and "Harry actions" APIs, used to query & unlock heroic abilities (rising strike, dash...) as well as basic abilities (roll, punch, sneak)
- "HeroicUnlock" event, invoked when the player gets a new skill from the heroic handbook the intended way
- "HarryDeath" event, invoked when Harry dies from any source (exact source is currently not reported)
- "HarryDamage" event, invoked when Harry takes damage from any source
- Stink bomb added as an inventory item (though because it is a cheat, it works a bit weirdly)
- Core game :
	- Removed the game's mutex, allowing players to start multiple instances on the same PC
	- Game window is no longer top-most (does not display on top of all other windows anymore)
- Mods :
	- New mod : **Play as anyone!** (replace Harry's model by an NPC model, still beta)
	- Randomizer : **item rando!** inventory items, abilities and shaman purchases can be shuffled together with each other, and appear at idol locations
	- CheatLab : Added roll, punch and sneak to the skills tab
	- CheatLab : Added "Kill all enemies" button. Currently struggles with a few enemies (e.g. snow scarabs, crocs, ...)
	- CheatLab : Added "Ender Pearl" cheat (Harry gets teleported on TNT hit)

Fixes :

- CheatLab : save slots not working
- CheatLab : health points no longer display at the center of the screen (force health bar to reload when "Give Stuff" is pressed)
- **Explorer softlock fix** has been made (and proven) speedrun-viable.

## v0.2.1

Additions :

- Added "speedrunFriendly" option (disables all mod features we're not sure are affecting gameplay or not)
- Randomizer : Insta-dash option (grant the player dash at the start for quicker games)
- CheatLab : Added a simple top-down camera mode
- CheatLab : "Teleport to explorer" cheat + "Give 5 idols" cheat

Fixes :

- Bushes not moving along with bush ninjas
- Incorrect reported size for `EUIObjectNode` type
- Randomizer : Starting area systematically had Valley of Spirits and Mama-Oullo Tower connected

## v0.2.0

Additions :

- Gizmod configuration : Bypass legal notice and splash screens on game startup (add `"skipSplashScreens=true"`)
- Save interface
	- Tampering with the game's own save variables
	- Adding custom, arbitrary save data to a game save
- Events
  - Override the music played upon starting the level ("LevelLoaded" event)
  - "BeastStateSwitch" event (everytime an enemy or NPC changes its AI state)
  - "BreakableBreak" event (stone pillars, pots, hay stacks, etc...)
  - "CinematicPlay" event (anytime a cutscene starts playing)
  - "CollectIdol" event
  - "PlantRustle" event (tallgrass and other plants moving when colliding with Harry or a projectile)
  - "ProjectileShoot" event (sling rocks, TNT, mangos, coconuts, porcupine spikes, etc...)
- New interfaces
  - Barebones HUD manipulation
  - Inventory interface (changing hotbar items, item in hand, unlocking shaman notes)


Fixes :

- Fixed typo "`MOUTAIN_NOTES`" in `ShamanShop`
- Fixed crashes with getting current level and listing entities



## v0.1.1

Fixes :

- Mole no longer fires at you (tied to Monkey Temple crash, this was due to type infos not being registered, I just forgot)
- Grabbing an artifact (spirit temples, St.Claire's camp) no longer crashes
- Load times are faster and more consistent (at least on my end)
- Explorers no longer hardlock **(Hurray, finally!)**
	Note : The method used for this fix still needs to be proved speedrun-friendly, that is, not giving advantage to players and not breaking other parts of the game.

## v0.1.0

Additions :

- Plugin interface
	- Dedicated configuration directory
- Inventory item interface
	- Unlocking, getting model ID, name, etc...
- Shaman shop interface
	- Overridable prices
- World interface
	- Getting all entities / entities of a specific type
	- Arbitrary projectile spawning
- Event-driven API for hooking actions to gameplay events
	- LoadLevelEvent : Called when a new level is requested to be loaded
	- LevelLoadedEvent : Called when a level has just finished loading (even after a respawn)
	- CollectItemEvent : Called when Harry collects a floating item (idol, explorer idol, temple artifact...)
	- ShamanPurchaseEvent : Called when the player selects an item in the shaman shop. The purchase might fail.
- Mod loader configuration :
	- Enabling / disabling mod loading altogether, without uninstalling Gizmod.
	- Showing a console for real-time info and error logging.
- Huge base of knowledge of the game's internal types, useable to alter object states and implement complex gameplay behavior seamlessly within the game.

Fixes :

- Native game bug : Sometimes, coming back from Monkey Temple to Flooded Courtyard causes a game crash.



## Pre-versioning

Before Gizmod, we used another pre-built mod loader.