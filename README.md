# Boron
<img width="60" height="60" alt="image" src="https://github.com/user-attachments/assets/276c5e4a-2821-4461-9245-51984a8e255d" />

A modifiyed/forked Erbium gameserver with my own features and fixes

### info and updates are coming soon.. :)


### Todo:

<details>
  

- [ ] **LateGame**
  - [ ] Realisic mooving bus  *(config + GUI toggle added, soon needs some more work)*
  - [ ] Custom lootpools.
  - [ ] Zone damage on older builds.
  
- [ ] **Creative**
  - [ ] Give "extra" ammo from menu.  *(config flag added, currently bugs out inventory)*
  
- [ ] **GUI**
  - [x] Player manager tab. (mostly done pretty much)
  - [x] Calendar tab. (e.g: full snow map on s11)  *(s11 snow wired; s13 water + s19 snow still needs so work tho)*
  - [x] LateGame tab. *(slots 1-5 + counts)*
  - [x] Pre-StartServer options (Main tab's new feature). (for manual server setup mode)  *(MANUAL_SERVER_SETUP + "Setup server" button done, now waits in the GUI before server init)*
  - [x] Zone planner. *(LateGame custom zones on the map, Ch2 Remix weekly maps + Reload maps added)*
  - [x] Fonts, icons and maps baked into the dll. *(only Boron.dll is needed now)*
  - [ ] Lategame Moving bus toggle (soon-ish or idk).
  
- [ ] **Gameplay**
  - [ ] Projectile guns on 28.xx and 29.xx versions. **5% Done** *(scaffold in Misc.cpp, hook disabled at :658)*
  - [x] Fix 16.xx crashes. (ServerHandlePickup was the issue nwo its fixed)
  - [ ] Some LTMs stuff.
  - [ ] Placement points for Arena.
  - [ ] Bosses on 12.xx, 13.xx, 14.xx **20% Done** ( this is buggy rn and laggy a bit but tested on 13.40 a few)
  - [ ] Fix autorestart (maybe in 6-7 weekls)

- [ ] **Commands**
  - [x] Server message. **100% done** (should work well on 1.8 - 21.00)
  - [ ] Faster item give.  *(ItemAliases.h resolver added, needs some command wiring tho)*
  - [ ] POI tp commands (hopefully on every season, later)

- [ ] **Versions** (not decided yet)
  - [x] 31.41 *(maybe but it should be less fcked)* **9.5% Done**


</details>

### Commands

<details>

Type these in the console as `cheat <command>` (cheats need `bEnableCheats = true`). `cheat` on its own prints the list in game.

**Match + storm**

| Command | What it does |
|---|---|
| `startaircraft` / `startbus` / `bus` | Starts the battle bus |
| `resumesafezone` / `r_zone` | Resumes the storm |
| `pausesafezone` | Pauses the storm |
| `skipsafezone` / `skipzone` | Skips to the next safe zone |
| `startshrinksafezone` / `startzone` | Starts shrinking the safe zone |
| `startevent` / `event` | Starts the live event for the current version |
| `sendmsg <message>` / `say` / `broadcast` | Sends a message to every player |
| `demospeed <speed>` | Sets the speed of the server |
| `timeofday <hour>` / `time` / `t` | Sets the time of day (0-23) |
| `pausetimeofday` / `pt` | Pauses/unpauses the time of day |

**Player**

| Command | What it does |
|---|---|
| `god` | Toggles god mode |
| `sethealth <0-100>` / `setshield <0-100>` | Sets your health / shield |
| `speed <speed>` | Sets your movement speed |
| `gravity <scale>` | Sets the gravity scale |
| `fly` / `flyspeed <speed>` | Toggles flying / sets fly speed |
| `skydive` | Toggles skydiving |
| `launch <X> <Y> <Z>` | Launches you |
| `changename <name>` / `name` | Changes your player name |
| `keepinventory` / `keepinv` | Toggles keeping your inventory on death |
| `infiniteammo` / `infammo` | Toggles infinite ammo |
| `infinitemats` / `infmats` | Toggles infinite mats |
| `infiniteall` / `infall` | Toggles both |

**Teleport**

| Command | What it does |
|---|---|
| `tp <X> <Y> <Z>` / `teleport` | Teleports to a location |
| `bugitgo <X> <Y> <Z>` / `tpgo` | Teleports to a location (BugIt style) |
| `center` / `00` | Teleports to the map center |
| `savewaypoint <name>` / `s` | Saves where you are as a waypoint |
| `waypoint <name>` / `w` | Teleports to a saved waypoint |

**Items**

| Command | What it does |
|---|---|
| `give <alias>[_rarity] <count>` | Fast item give (ex: `give pump_vr`, `give scar_sr`, `give minis 6`) |
| `itemalias` / `alias` | Lists the item aliases for `give` |
| `giveitem <WID/path> <count>` | Gives you an item by path |
| `spawnpickup <WID/path> <count>` | Drops a pickup where you are |
| `mods` | Lists the mod slots on your held weapon |
| `mod list` | Lists every weapon mod on this build |
| `mod <name> [force]` | Puts a mod on your held weapon |
| `mod all` / `clear` / `rand` / `fun` | Maxes, clears, randomizes or chaos-rolls your mods |

**World**

| Command | What it does |
|---|---|
| `spawnactor <class/path>` / `summon` | Spawns an actor 5 meters in front of you |
| `spawnbot` / `bot` | Spawns a player bot where you are (WIP, needs fixes still) |
| `spawnai` / `ai` | Not done yet, this would spawn a STW hust btw (TODO: actually make it work) |
| `resetbuilds` / `reset` | Removes every player build on the map |

</details>

### Configs

<details>

Everything is in `Erbium/Erbium/Public/Configuration.h`. Change it and rebuild, or use the GUI for the ones it has.

**Defines (top of the file)**

| Define | What it does |
|---|---|
| `MANUAL_SERVER_SETUP` | The server waits for you to press "Setup server" in the GUI instead of starting the playlist by itself (for testing) |
| `BORON_LOGS` | Prints every `[Boron]` log line. Off = only errors/warnings |
| `HITSCAN_WEAPONS` | Old CH5 hitscan stuff, leave it off |

**FConfig (server)**

| Setting | What it does |
|---|---|
| `Playlist` | The playlist the server runs. Uncomment the one you want (paths for every season are in the file) |
| `MaxTickRate` | Server tick rate (default 120) |
| `Port` | 7777 or 7778 |
| `bEnableIris` | Iris replication (needed on newer builds) |
| `bGUI` | The Boron GUI window |
| `bUseStdoutLog` / `bSaveConsoleLog` | Writes the log to `stdout.log` / `Boron_Console.txt` next to the exe |
| `bCustomCrashReporter` | Boron's own crash reporter |
| `bGameSessions` | GSS for matchmakers/backends (WIP) |
| `CreativeModeConfig` | Custom creative island (`bCustomMap` + `CustomMapDefinition`) |

**GameRuleConfig**

| Setting | What it does |
|---|---|
| `bEnableCheats` | Turns on the `cheat` commands |
| `SiphonAmount` | Health/shield per elim, 0 = off |
| `bInfiniteMats` / `bInfiniteAmmo` | Infinite mats / ammo |
| `bForceRespawns` + the `Respawn*` values | Respawns with custom height and time (build the client with it too) |
| `bJoinInProgress` | Lets players join a match that already started |
| `bAutoRestart` | Restarts the server after a match (WIP) |
| `bKeepInventory` | Keep your inventory on death |
| `bLWM_AI` | NPC + boss AI (move/shoot). Turn it off on weak PCs |
| `bCreativeExtraAmmo` / `bCH5AutoPickupWeapons` | Buggy, don't use them |

**LategameConfig**

| Setting | What it does |
|---|---|
| `bLateGame` | Turns on LateGame |
| `LateGameZone` | Starting zone (3 is nice for Reload LateGame) |
| `bLateGameLongZone` | Zone stays open a long time |
| `bLateGameMovingBus` | Moving bus (WIP) |
| `bPullGamemodeLootPool` | Gives loot from the gamemode's own pool (ex: OG mode gives OG loot) |
| `bLateGameVersionized` | Loot picked per version |
| `bLateGameCustom` + `CustomSlot1-5Item` / `Count` | Your own 5 loadout slots |

**Others**

| Setting | What it does |
|---|---|
| `DiscordWebhookConfig::WebhookURL` | Sends server status to a Discord webhook |
| `RewardConfig` | V-Bucks on kill/win through your backend (WIP) |

</details>

### S30+ EXPERMENTAL Support info.

<details>

Currently the only versions that are "supported" are below:

| Version | Season | Status | Progress |
|---|---|---|---|
| v30.10 | Chapter 5 Season 3 | Supported | Playable, everything but vehicle mods |
| v30.30 | Chapter 5 Season 3 | Supported | In game, bus + skydive work |
| v31.00 | Chapter 5 Season 4 | Supported | In game, match flow works. Drones only break from shotguns |
| v31.10 | Chapter 5 Season 4 | Supported | In game, bus + glider work |
| v31.20 | Chapter 5 Season 4 | Supported (both CLs) | CL1 + CL2 in game |
| v31.40 | Chapter 5 Season 4 | Supported (both CLs) | CL1 + CL2 in game |
| v30.20 | Chapter 5 Season 3 | Supported | **~40% Done** |
| v30.40 | Chapter 5 Season 3 | Supported | **~40% Done** |
| v31.30 | Chapter 5 Season 4 | Supported | **~41% Done** |
| v31.41 | Chapter 5 Season 4 | Supported | **~41% Done** |
| v32.00 | Chapter 2 Remix | Supported but still missing a bit | **27% Done** |
| v32.11 | Chapter 2 Remix | Supported but still missing a bit (Oasis reload works now!) | **27% Done** |
| v33.00 | Chapter 6 Season 1 | Supported (both CLs) | BR, OG mode, Reload Lategame + zone planner work on both CL1 and CL2 |
| v33.10 | Chapter 6 Season 1 | Supported | BR, OG mode, Loot Island |
| v33.11 | Chapter 6 Season 1 | Supported (new) | In game |
| v33.20 | Chapter 6 Season 1 | Supported (CL1, new) | In game |
| v33.30 | Chapter 6 Season 1 | Supported should work bette now | **6% Done** |
| v34.00 | Chapter 6 Season 2 | Supported (CL1) | In game, looting, harvesting, doors and ammo work |
| v34.10 | Chapter 6 Season 2 | Supported (new) | In game, sprint, mantle and Pump & Dump work. Season items still missing. Needs the `GFP_CreativeRoot` install tag or sprint + mantle break |
| v34.20 | Chapter 6 Season 2 | Supported (new) | BR, OG mode, Reload (Venture), sprint, mantle and Pump & Dump work. Season items still missing. Needs the `GFP_CreativeRoot` install tag or sprint + mantle break |
| v34.30 | Chapter 6 Season 2 | Supported (BR, OG mode, Reload with Slurp Rush map) | BR, OG mode, Reload (Slurp Rush), door bash work |
| v34.40 | Chapter 6 Season 2 | Supported (BR + OG mode work) | **~20% Done** - BR, OG mode + OG loot, Pump & Dump work. Still broken: Kneecapper, Mortal Kombat items, sticky grenade launcher |

**Coming next:** more v33+ versions.

</details>

### Notes

<details>

- **Streamed maps:**  On 32.xx+ *Reload* and on Ch6 *Blitz Royale* and other maps (exept OG mode) are **Streamed** by the game so for that to work you will need the right version's paks from [**Here**](https://github.com/KPMisParrot/Fortnite-Streamed-Maps-Archive) AND *Blitz Royale* had diffrent weeks and upadtes of it so you can find those in the same archive as well.
- **Oasis (Reload):** on 32.xx the client needs **BoronClient.dll** too, it loads the Oasis map on the client side.
- **S30+ playlists:** use the `/BRPlaylists/...` paths, "durian" doesnt exist on s30+.
- **Slow PCs:** S30+ builds are heavy, run them from an SSD if you can and close other apps, the server waits for your loading screen to drop before the warmup starts.
- later ill include more info here ig

</details>


If any1 has any suggestions what commands, fixes, gui additions i should add let me know.

---


<details>
  
<summary>Erbium</summary>

Erbium is a WIP universal gameserver for Fortnite.

[**Erbium discord**](https://discord.gg/WxNEGBxfKq)

## Features
- **Version support**: Erbium supports version 3.4 (season 3) to 19.40 (chapter 3 season 1).
> Erbium also has partial support for 1.7.2 (season 0) to 3.3 (season 3) & 20.00 (chapter 3 season 2) to 30.00 (chapter 5 season 3)
- **Easy to use**: Erbium is designed to be fast & easy to configure for new users.

## To-do
- **Creative**
- **XP**
- **Quests**

## Configuration
- In order to change options, go to Erbium/Public/Configuration.h & configure to your liking!

> If you have issues with a specific version or find a bug, please make an issue.

> Contributions are highly appreciated!
</details>


> ## Credits
> If you use this, please give credits to: [Ploosh](https://github.com/plooshi).
> 
> Credit to Milxnor for parts of Finders.cpp
>
> [Andreu](https://github.com/andreux2025) for bosses on C2S4
>
> [Fmgnio](https://github.com/Fmgnio) for providing the 30.40 (public) exe and others too
>
> Lunar for the proper building editing + looting reference code (33.30 edit/loot work) <3
