# Valdis Story PSVITA — Roadmap

[Español](ROADMAP.md) · **English**

Updated: 2026-12-08. Version: **1.3.0**.

Legend: ✅ verified ON THE VITA · 🖥️ tested on PC only · ⬜ pending · 🔶 improved, something left

This is the English version. The [Spanish roadmap](ROADMAP.md) keeps the detailed engineering notes and console measurements; here the history is summarised.

## Pending after 1.0

| # | What | Status |
|---|---|---|
| F.1 | AOT 0.9.4 installed, launched and played by the user | ✅ (30 Nov) |
| F.2 | **New Game → -Extra Modes-**: row, page, back and cancel | ✅ (30 Nov, screenshots) |
| F.6 | Level cap 99: 1.0.1 uses a flat curve, 12,600 per level from 20 on (chosen by the user). Still to be seen on the Vita | 🖥️ |
| F.4 / F.5 / F.7 | Lvl1 (armors and Master Scrolls), Masterquest frame rate with x2 and x3 in more rooms, boss rewards with a smaller HUD | 🔶 no bugs reported by the user; not checked one by one. x3 + 6 extras in outer_slum_2: 40–57 fps |
| F.9 | Masterquest submenu: tested by the user; English text added in 1.0.1 | ✅ submenu (7 Dec) · 🖥️ English |
| F.11 | Test the public 1.0 VPK on the Vita and attach it to the release | ⬜ |
| F.12 | Cheats menu and its button combo removed in 1.2.0; "Performance" moved to MODS | 🖥️ (8 Dec) |
| F.13 | 15 free fonts (SIL OFL 1.1) bundled in the VPK, under MODS → Font; more `.ttf` files can be added in `ux0:data/valdis/fuentes/` | ✅ (8 Dec, seen by the user on the 1.0.1 AOT build) |

## Future: Dark Souls mode (requested by the user, 30 Nov)

**Phases 1, 2 and 3 done (8 Dec).** Phase 3: another point in a learned skill raises its effect along a flattening curve (+7% at 1 point, +140% at 25, +275% at 99; each icon shows the points spent), on 36 skills: 26 stat skills and 10 combat ones (seen on Vita: spending the point and the on-screen text; saving and reloading extras not tested). On Vita: menu, carry-over, slot reload, enemy health and double experience; level 999 and limits on PC only. New Game → Extra Modes → **Dark Souls**: pick a source save and the same character. Level, attributes, skills, weapons, spells, gear and souls are kept; the story starts over. Each run adds +50% enemy health and +25% damage and doubles experience (enemies, bosses and rewards): x2, x4, x8…; NG+ counter in `save/darksouls.txt`; level cap 999, with limits to avoid immunity and runaway speed: damage reduction at most 80%, and soul bonuses add at most +0.5 speed (movement and attack) and +0.2 life and mana leech. Seen on PC: menus, a level 20 Wyatt carried over and scaled enemy health (25 → 38). Not tested: the counter rising on victory, damage taken and bosses. Pending: a different percentage per skill.

| # | Idea |
|---|---|
| DS.1 | **Chained New Game+:** beating the game starts a new run, with stronger enemies each time |
| DS.2 | **All weapons and skills** are kept |
| DS.3 | **Much higher level cap**, ideally **999**, with its own experience curve |
| DS.4 | **Repeatable skill points:** invest several times in the same skill, each point adding an extra percentage, ideally a different one per skill |
| DS.5 | **Run counter:** save and show how many times the game has been beaten (New Game +1, +2…) |

To decide before starting: enemy health and damage growth per run and any limit; the curve up to 999; percentage and limit per skill; what else carries over (equipment, items, souls); where the counter is shown. Numbers, bars and text boxes must be checked at level 999.

### Not thoroughly checked 

| Item | Status |
|---|---|
| 2.1–2.7 Full campaign | ✅ (7 Dec, confirmed by the user) |
| 3.3 Suspend and resume in the middle of a game | ✅ (7 Dec, confirmed by the user) |
| 4.1 / 4.4 Comfort of L/R and the rear touch pad | ⬜ by hand |
| 1.7 Attack animations · 9.7 icons of items dropped by enemies | 🖥️ |
| 9.1 Crash when opening a chest: confirm with a long session | 🔶 fixed |
| 9.6 Spanish translation: some bestiary (Lore) descriptions and drawn text remain in English | 🔶 |

### Known limitations

- 9.13: GPU crashes have been seen with the console overclocked. Parked, cause not confirmed.
- The public VPK (interpreter) is slower than the AOT build each user compiles from their own copy.
- In save slots, "Lv/Time/Crew/Location" stay in English: they are part of the game's artwork.
- Boss Rush: Ruckjahl and possessed Dhistahn only appear if they were already recorded by playing the story.

### Other ideas

8.3 Randomizer · 8.4 save and inventory editor · 8.5 Boss Rush polish · more speed in the public build · 5.6 ARM code generation (stays optional).

## Done so far

### Verified on the console

- Your Steam `data.win` is converted on the Vita itself (49 MB RAM peak).
- Native code (AOT): 6072 of 6072 scripts.
- Boss fight (Azudor) and the heaviest room (430 instances) at 60 fps.
- Tour of all 245 rooms: 211 without a single dropped frame; 0.32 % dropped overall.
- 74-minute stress session with the AOT build: no crashes, memory stable.
- 28 bosses in their own rooms without crashes, at 60 logic steps per second.
- A 42-minute game played by hand up to the ice boss without crashes.

### Performance

- Cold start from 21.6 to 7.6 s to the first frame.
- LZ-compressed textures, background texture and music loading, neighbouring rooms preloaded.
- Lower per-enemy cost, 30 fps drawing when logic cannot keep up (logic stays at 60 steps).
- Fixed slowdowns in the beam fights (El Manawar, Abbigail).
- On-console AOT for the public build: the Vita translates the game code itself.

### Features

- MODS menu: language (English or Latin American Spanish), fonts and text size, Vita button icons, rear pad zones, HUD size.
- CHEATS menu (SELECT + L + R).
- Local achievements with an in-game screen.
- One-command AOT build from your own copy (`tools/build_aot_vpk.sh`).
- Own LiveArea and icon.
- Extra modes, unlocked by finishing the game:
  - **Boss Rush:** 20 story bosses in a row.
  - **Lvl1:** no levelling; all weapons, armors, base spells, double jump and 3 Master Scrolls.
  - **Masterquest:** enemies x1–x3 plus 0–6 random extra enemies per room; optional level cap of 99.

### Fixes

- Chest crash after long sessions (sound cache), train travel draw order, empty textures, Quit to main menu, GFX Low flicker and speed, item icons.

### Changes of 30 November (0.9.4-alpha and 1.0)

| # | Change |
|---|---|
| 10.9 | New modes moved from the main menu into **New Game → Extra Modes** (press up from Normal) |
| 10.10 | Boss rewards were drawn behind the rating panel; now drawn in front, as in the original game |
| 10.11 | Masterquest level cap 20 or 99. Levels past 20 are earned in combat, with a softer curve (14,000 + 700 per level above 20); the game's other experience rules still apply. A Spanish-language bug that showed MAX instead of the experience was fixed **1.0.1 (7 Dec):** the curve is now flat, 12,600 per level from 20 on. |

## Testing tools and project rules

- Test files go in `ux0:data/valdis/save/` (room warps, room tour, stress, god mode, profilers). See [TESTING.md](TESTING.md) (Spanish).
- Target 60 fps. In the heaviest rooms at least 30 fps is acceptable only if logic stays at 60 steps per second.
- Priority: stability and a 1:1 match with the original game.
- Default clocks are 500/222 MHz. Raising them is the player's choice (more heat and wear).
- "Works" is only said about things seen on a real Vita.
- No game data or code derived from the game is ever published.
