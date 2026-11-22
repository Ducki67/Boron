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

### S30+ EXPERMENTAL Support info.

<details>

Currently the only versions that are "supported" are below:

| Version | Season | Status
|---|---|---|
| v30.20 | Chapter 5 Season 3 | Supported |
| v30.40 | Chapter 5 Season 3 | Supported |
| v31.30 | Chapter 5 Season 4 | Supported |
| v31.41 | Chapter 5 Season 4 | Supported |
| v32.00 | Chapter 2 Remix | Supported but still missing a bit|
| v32.11 | Chapter 2 Remix | Supported but still missing a bit (Oasis reload works now!) |
| v33.00 | Chapter 6 Season 1 | Supported (both CLs: BR, OG mode, Reload Lategame + zone planner) |
| v33.30 | Chapter 6 Season 1 | Supported should work bette now |
| v34.30 | Chapter 6 Season 2 | Supported (BR, OG mode, Reload with Slurp Rush map) |
| v34.40 | Chapter 6 Season 2 | Supported (BR + OG mode work) |




- Progress (30.20): **~40% Done**

- Progress (30.40): **~40% Done**

- Progress (31.30): **~41% Done**

- Progress (31.41): **~41% Done**

- Progress (32.00): **27% Done** (currently being worked on)

- Progress (32.11): **27% Done** (currently being worked on)

- Progress (33.00): BR, OG mode, Reload Lategame + zone planner work on both CL1 and CL2

- Progress (33.30): **6% Done** (currently being worked on)

- Progress (34.30): BR, OG mode, Reload (Slurp Rush), door bash work

- Progress (34.40): **~20% Done** (currently being worked on) - BR, OG mode + OG loot, Pump & Dump work. Still broken: Kneecapper, Mortal Kombat items, sticky grenade launcher

## Notes:

- **Streamed maps:**  On 32.xx+ *Reload* and on Ch6 *Blitz Royale* and other maps (exept OG mode) are **Streamed** by the game so for that to work you will need the right version's paks from [**Here**](https://github.com/KPMisParrot/Fortnite-Streamed-Maps-Archive) AND *Blitz Royale* had diffrent weeks and upadtes of it so you can find those in the same archive as well.
- **Oasis (Reload):** on 32.xx the client needs **BoronClient.dll** too, it loads the Oasis map on the client side.
- **Coming next:** v33.10, then v30.10, v30.30, v31.00, v31.10 and v31.20.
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

