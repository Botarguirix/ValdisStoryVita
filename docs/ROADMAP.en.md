# Valdis Story PSVITA — Roadmap

[Español](ROADMAP.md) · **English**

Updated: 2026-11-30. Published version: **v0.9.4-alpha**. Next: **1.0, the final version, without the alpha tag**.

Legend: ✅ verified ON THE VITA · 🖥️ tested on PC only · ⬜ pending · 🔶 improved, something left

This is the English version. The [Spanish roadmap](ROADMAP.md) keeps the detailed engineering notes and console measurements; here the history is summarised.

## Road to 1.0

1.0 ships once the game with the latest changes **has been installed and tested on a PS Vita**. Until then the version stays at 0.9.4-alpha.

### Step 1: install and test on the Vita

| # | What to check | Status |
|---|---|---|
| F.1 | Build the AOT version with the 30 Nov changes and install it | ⬜ |
| F.2 | **New Game → -Extra Modes-**: enter, go back and cancel. The main menu matches the original game (10.9) | 🖥️ |
| F.3 | Boss Rush, Lvl1 and Masterquest start from that page | 🖥️ |
| F.4 | Lvl1: 16 armors and 3 Master Scrolls (10.4) | 🖥️ |
| F.5 | Masterquest: populated rooms in several areas (10.3) and frame rate with x2 and x3 (10.2) | 🔶 menu and activation seen on the Vita with the previous build; frame rate not measured |
| F.6 | Masterquest with level cap 99: level past 20 by playing, save, load and check the Status screen (10.11) | 🖥️ |
| F.7 | Boss rewards drawn in front of the rating panel, also with a smaller HUD (10.10) | 🖥️ at 100 %; smaller HUD not checked |
| F.8 | Bugs found while testing: listed in section 10 of the Spanish roadmap and fixed before 1.0 | ⬜ |

### Step 2: publish 1.0

| # | Task | Status |
|---|---|---|
| F.9 | English text for the Masterquest submenu (10.8) | ⬜ |
| F.10 | Bump the version to 1.0.0 (bubble, LiveArea and README), without "alpha" | ⬜ |
| F.11 | Build the public VPK (no game code) and **test it on the Vita**; then reinstall the personal AOT build | ⬜ |
| F.12 | GitHub release `v1.0.0` (not a pre-release) with that VPK attached. The AOT build is never uploaded | ⬜ |

### Not thoroughly checked (does not block 1.0 unless a bug shows up)

| Item | Status |
|---|---|
| 2.1–2.7 Full campaign with all 4 characters, endings, save and load, menus and audio | ⬜ still needs a complete playthrough by hand |
| 3.3 Suspend and resume in the middle of a game | ⬜ |
| 4.1 / 4.4 Comfort of L/R and the rear touch pad | ⬜ by hand |
| 1.7 Attack animations · 9.7 icons of items dropped by enemies | 🖥️ |
| 9.1 Crash when opening a chest: confirm with a long session | 🔶 fixed |
| 9.6 Spanish translation: some bestiary (Lore) descriptions and drawn text remain in English | 🔶 |

### Known limitations

- 9.13: GPU crashes have been seen with the console overclocked. Parked, cause not confirmed.
- The public VPK (interpreter) is slower than the AOT build each user compiles from their own copy.
- In save slots, "Lv/Time/Crew/Location" stay in English: they are part of the game's artwork.
- Boss Rush: Ruckjahl and possessed Dhistahn only appear if they were already recorded by playing the story.

### Ideas for after 1.0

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

### Changes of 30 November (v0.9.4-alpha, tested on PC only)

| # | Change |
|---|---|
| 10.9 | New modes moved from the main menu into **New Game → Extra Modes** (press up from Normal) |
| 10.10 | Boss rewards were drawn behind the rating panel; now drawn in front, as in the original game |
| 10.11 | Masterquest level cap 20 or 99. Levels past 20 are earned with the game's own experience curve and rules, so reaching 99 is slow |

## Testing tools and project rules

- Test files go in `ux0:data/valdis/save/` (room warps, room tour, stress, god mode, profilers). See [TESTING.md](TESTING.md) (Spanish).
- Target 60 fps. In the heaviest rooms at least 30 fps is acceptable only if logic stays at 60 steps per second.
- Priority: stability and a 1:1 match with the original game.
- Default clocks are 500/222 MHz. Raising them is the player's choice (more heat and wear).
- "Works" is only said about things seen on a real Vita.
- No game data or code derived from the game is ever published.
