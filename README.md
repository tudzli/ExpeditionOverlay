# ExpeditionOverlay

[Português (Brasil)](README.pt-BR.md)

A small Windows overlay for **Path of Exile 2** Expeditions. It reads the runes on screen, recommends which line to take on each Remnant, shows estimated reward values, draws a suggested explosive route and labels the island rumours on the Atlas. You make every choice and place every explosive yourself.

This product isn't affiliated with or endorsed by Grinding Gear Games in any way.

## Read this first: the route generator and your account

**The route is a suggestion, not a guarantee.**

- It is an estimate. It does **not** promise the best possible route, any specific loot, or that every explosive will hit what the drawing shows. Check the drawing before you place explosives.
- The rune weights used in the calculation are **this program's own estimates**, built around default lists you can edit. They are not game data and not drop rates.
- It only knows what it can read from the screen. Icons can be hidden, misread or missed, and it may fail to find the Detonator or your character.
- Reward prices are approximate and can be old or unavailable.

**Account risk.** Grinding Gear Games publishes [rules for third-party apps](https://www.pathofexile.com/developer/docs). For apps that use information from the screen they say:

> "Reading from the screen or clipboard may only be performed once per manual key press."

and that going against their guidelines or Terms of Use "can result in account termination for you *as well as* your users." **This program reads the screen automatically, several times per second, so it does not follow that rule.** It sends no keys or clicks, but that does not remove the risk. Use it at your own risk.

## Requirements: set up the game first

**In the game's map settings, use these values:**

| Setting | Value |
|---|---|
| Map Zoom | 0% |
| Map Transparency | 100% |
| Landscape Transparency | 0% |

![Game map settings: Landscape Transparency 0%, Map Transparency 100%, Map Zoom 0%](images/map-settings.png)

The program reads the icons on the map, so use these settings for map labels and routes. It does not check or change them for you.

What the program also depends on:

- **64-bit Windows.** On processors with AVX2 the program uses a faster code path automatically; on other processors it runs the standard one. There is nothing to choose.
- The game window must be titled `Path of Exile 2` (the normal PC client) and be the **active window**. It does not read while you are in another window.
- Made for **1920x1080**. Smaller windows are unreliable: at 1280x800 the Detonator and your character are not found (no route) and false map marks appear; at about 760 pixels high, runes may not be read at all.
- Recognition is built for the **English game client**.
- `logs\Client.txt` in the game folder is used to detect the area. Without it rune advice still works, but the route generator and the Atlas rumour labels are not available.

Use **Windowed Fullscreen** (or windowed) mode.

## Features

### Rune advice
- Reads the Remnant panel and marks the recommended line, for example `TAKE line N`, `WORTH A REROLL`, `BIG (N runes): line N`, `Best option: line N`, `SWAP to line N`, or `Already chosen: ...`.
- Labels next to each line show the propagating (golden) runes it passes on and the reward value. It tells you when a rune does not propagate, already propagates (no stacking) or repeats another Remnant.
- Warns you when a line would also propagate a level 1 (Bad) rune, or when a choice is locked because Liquid Verisium was already used.
- Keeps track of the runes already propagating on the island. Click one of the "Propagating" chips to remove it, or use **Reset island**.

### Your rune levels
The **Runes** button opens six levels, from **6 Excellent** down to **1 Bad**. Drag a rune to change its level or its priority, or click it to mark it as already propagating. Defaults:

| Level | Meaning | Runes |
|---|---|---|
| 6 Excellent | Take first | Opulent |
| 5 Great | Worth a lot | Power, Death, Oath |
| 4 Good | Worth taking | Bond, Time, Soul, Rebirth |
| 3 Common | Worth little | Wisdom, Fire, Cold, Lightning, Moon, Sky, Earth, Tidal, Momentum, Rage, Stone, Life |
| 2 Weak | Almost nothing | Ward, Arcane, Electrocuting, Vision, Tempest, Celestial, Volcanic, Bloodletting |
| 1 Bad | Counts against | Toxic, Adaptive, Prismatic, Protective, Cyclonic |

### Map labels (on by default)
With the map open, each known Remnant gets a label with its reward value (`~` = built-in reference price, `?` = unknown), its number of runes (on a green background from 7 up) and its propagating runes (3-letter names or icons). The label gets a gold background when the value reaches your filter, and low values are dimmed.

An **outline** around a label means you can still change that Remnant. It only appears after you have opened that Remnant's panel and the program has seen that it is not locked:

- **Orange:** the program thinks a reroll is worth it.
- **Green:** a reroll is still available, but not recommended.
- **No outline:** locked, or not known yet.

Map labels are the heaviest feature on the CPU and may lower your FPS. You can turn them off in **Options > Map**.

### Route generator
- On the Expedition island, open the map, walk past the Remnants so they can be read, then click **Generate route**. **Clear route** removes it.
- It draws where to place the explosives and which line to swap to or pick at each Remnant, and shows the route value.
- It reads the number of explosives from the game. If some are already placed, it continues from the last one (up to 99).
- If it cannot see the Detonator, stand next to it and click **Standing at the Detonator**.
- It tells you what is wrong when it cannot plan, for example `Open the map`, `Show every placed explosive on the map` or `Something changed: generate again`.

Two route types (**Options > Route**):

- **Optimal:** best total, big Remnants tend to go last.
- **Reward rush:** the most valuable rewards first.

The same tab has the number of explosives, explosive placement range % and explosive radius %. These are read from the game, so change them only if they are wrong. **Measure** calibrates them: before the first explosive, open the map and hold the explosive far from the Detonator (it waits up to 20 s).

In your hideout you can also open the next map's window on the Atlas: the program reads its explosive range and radius modifiers and applies them to the next island (kept for 15 minutes).

### Reward prices
Prices come from [poe2scout](https://poe2scout.com) and can be shown in Divine, Exalted or Chaos Orbs. Rewards worth at least your filter value (default: 1 Divine) come first. The default league is `Conquerors of Wraeclast`; it can be changed with `liga=` in `ExpeditionOverlay.ini`, in the data folder.

### Atlas rumours (on by default)
In the hideout or in town, while the **Uncharted Waters / Island Rumours** window is visible, each line gets a label with a grade and what it does (green S/A, yellow B, orange C, red D/F). The label disappears with the window. Turn it off in **Options > Map**. Grades come from [exphelper.net](https://exphelper.net).

Nine phrases were checked against real screenshots: `It's dry at least`, `Cold as ice`, `Nothin' to drink`, `Sulphite!`, `Bleak and awful`, `End of the circle`, `Endless cliffs`, `Warm but risky` and `Unknown ruins`. The other eleven are read by assembling the phrase from letters cut from those nine. When in doubt the label shows a grey `?`, and a small crop of that line is saved in the `rumores` folder of the data folder (up to 30 files); nothing is sent anywhere. You can change grades and texts in `rumores.txt`, in the data folder (created the first time the window is seen); a phrase you add there is also tried letter by letter. This needs the game's `Client.txt` log, which tells the program you are outside a map.

### Stops after detonation
When the program sees the Detonator counter reach 0 and then grey out, the overlay hides and stops reading the screen. It comes back in the next area, or when you click the tray icon.

### Three window sizes and the tray
The three buttons at the top switch size with one click; **Runes** and **Options** work in all of them and, when closed, take you back to the size you chose. The program reopens at the last size and place.

| Size | What it shows |
|---|---|
| **Full** (three lines) | Everything: rune advice, propagating runes, route generator, hideout prices. |
| **Essential** (two lines) | Status bar and, during an Expedition, a short route bar: **Generate route**, **Clear** and `8/8 · value`. Warnings and **Standing at the Detonator** appear only when needed. |
| **Minimum** (one line) | A single bar with a short summary, or the reason when the dot is orange. No route generator: switching to it erases a drawn route. |

- Rune labels over the game and Atlas rumours keep working in all three sizes, so screen reading continues in Minimum too.
- **Options > Program** sets the panel size (90% to 150%) and transparency (0% to 40%). A short setup guide appears on the first run.
- Right-click the tray icon for Show, Runes, Options and Exit.
- The status dot is green when all is well, orange when something needs attention and grey while waiting for the game.
- The tray icon (next to the Windows clock) brings the panel back after a detonation; when the panel is visible, clicking it shows or hides the rune lists.
- **X** closes the program.

### Language
The interface is available in English and Portuguese. **It starts in English.** For Portuguese, go to **Options > Program** and pick **Brazilian Portuguese**; your choice is kept. When you update from 1.0.0, the first run switches to English once.

## Install and use
1. Download `ExpeditionOverlay.exe` from [Releases](https://github.com/tudzli/ExpeditionOverlay/releases/latest).
2. Put it anywhere you like, even the desktop (not "Program Files", or it cannot update itself).
3. Set up the game as shown in [Requirements](#requirements-set-up-the-game-first). Run the program, then start Path of Exile 2. Everything it saves goes to the data folder, `%LOCALAPPDATA%\ExpeditionOverlay` (settings in `ExpeditionOverlay.ini`, prices in `precos.txt`, rumour list in `rumores.txt`); **Options > Program > Open data folder** opens it. If you used an earlier version and are downloading by hand, replace the old exe **in the same folder** before the first start. The first start copies the files from the `configs` folder next to the exe; nothing is deleted, so you can remove that folder yourself afterwards. If the data folder cannot be used, the program falls back to `configs` next to the exe.
4. Use **Windowed Fullscreen** or windowed mode.

The exe is **not code signed**, so Windows may show "Windows protected your PC". If you downloaded it from this page and trust it, choose "More info" > "Run anyway". Antivirus software may also flag it.

## Updates
On every start, and when you click **Check for updates**, the program asks GitHub for the latest release. **Nothing is downloaded until you click Update**, and it installs only while you are in a hideout or town, or with the game closed. The download is checked against the size and SHA-256 reported by GitHub, and your settings are kept. The previous version stays next to the exe as a hidden `ExpeditionOverlay-velho.exe` until the new one deletes it. There is no separate signature: the check trusts this GitHub account.

## What it reads and what it connects to

**On your computer**
- **The game window's picture**, only while the game is the active window. On processors with AVX2 the program takes it with Windows screen duplication (DXGI), which hands it a picture of the whole monitor the game is on; it reads what is inside the game window, plus a few scattered points to tell whether the picture is black. On other processors, or if that is not available, it copies the game window area the usual Windows way. The picture is processed in memory and is never sent anywhere. The only part saved to disk is the small crop of an unrecognised Atlas rumour line (folder `rumores` in the data folder).
- **The game's `logs\Client.txt`** (read only), to know which area you are in. To find it, the program asks Windows where the game's exe is located.
- **The Windows Defender event log** (read only), at start: only detections of this app's exe from the last 30 days, to write the alert name, time and action in the error log. No paths are saved.
- It **does not** read or change the game's memory, and **does not** send keys or clicks to the game.

**On the internet** (HTTPS only)
- `api.poe2scout.com`: prices. Only the league name is part of the request. While the program is open, prices are refreshed every 5 minutes, only in a hideout or town, or with the game closed (about 6 MB of data per refresh, before compression). The manual **Refresh prices** button follows the same rule. The request identifies itself as `ExpeditionOverlay` with a link to this repository.
- `api.github.com` and `github.com` (including GitHub's download servers): update check and download.

As with any web request, those services can see your IP address.

## Reporting a problem
The program keeps a short error log, `error-log.txt`, in the data folder (`%LOCALAPPDATA%\ExpeditionOverlay`), with the last 10 sessions: version, Windows version, screen size and error codes, including crashes and sessions that ended without closing. **It stays on your PC; nothing is sent.** To report a problem, click **Options > Program > Copy error report** and paste it into your message. If the program closes by itself, open it again first, then copy the report.

## How the calculation works

Everything below is a heuristic: a set of rules chosen to be useful, not a simulation of the game's drops.

### 1. What each line is worth
Lines are compared in chaos: the **reward price** plus what the **new runes** on the line are worth. A rune that already propagates adds nothing.

| Level | Chaos per rune-slot it covers | Weight in the route score |
|---|---|---|
| 6 Excellent | 0.96 | +3 |
| 5 Great | 0.38 | +1.2 |
| 4 Good | 0.26 | +0.8 |
| 3 Common | 0.04 | +0.12 |
| 2 Weak | 0.02 | +0.05 |
| 1 Bad | -0.02 | -0.05 |

A golden rune counts on this Remnant and on the ones blown up after it (taken from the route; without a route, 20 rune-slots are assumed, or none for a Remnant with 7 or more runes). A rune that is not golden only counts for level 6, and only on its own Remnant. The number of rune-slots of a Remnant is multiplied by 1.6 when it has 7 or more runes.

### 2. Which line is recommended on one Remnant
1. If any line has a **reward worth at least your filter**, the most expensive one is chosen.
2. Otherwise the lines are compared in pairs. Between lines without a new level 6 rune, the runes can make up at most 5 chaos of difference; a line with a new level 6 rune has no such limit.
3. A line that brings a new level 6 rune is preferred if it costs no more than 25% of the reward, including rewards above your filter.

A route keeps the line you already have recorded when the gain from swapping is under 0.5 chaos.

### 3. When it suggests a reroll
- Without a route: when no line meets your filter or brings a new golden rune of level 4 to 6 (or a new Opulent), and the Remnant has 5 runes or fewer. If at least 3 Remnants are chosen and all have 5 or more, the limit becomes 6.
- With a route, it depends on the Remnant's position. Remnants with 7 or more runes are never rerolled, and neither is one that offers a level 6 rune you do not have yet.
  - **Last third of the route** (few are left to inherit): with 4 runes or fewer, reroll if it is the very last one or it offers no new golden rune of level 4 to 6; with 5 runes, reroll if it offers no new rune of level 4 to 6 or the first level 3 rune; with 6, keep it.
  - **Earlier:** reroll if it offers no golden rune of level 4 to 6 that the others do not already pass on, and it is either within the limit above or in the first third of the route.
- Never for a locked Remnant.

### 4. How the route is chosen
The program reads the icons on the map, learns the shape of the island and the areas it cannot cross, and searches which Remnants to take, in which order and where to put each explosive. It leaves a small safety margin (1.5% on placement range, 5% on blast radius). Candidate routes are compared in this order:

1. **Rewards worth at least your filter** come first (highest total value). Their runes do not matter here.
2. Then, if some route takes **every Remnant**, it wins over one that leaves any out.
3. Then the **total route score**. For each Remnant: `rune-slots (x 1.6 if 7+) x max(0.2, 1 + sum of the weights of the different runes active on it)`, where the golden runes of all Remnants blown up before it are active too. Rewards below the filter add about 3 points per chaos.
4. Among routes within **5%** of the best score, the one with more "volume" wins: `runes x (1 + 0.25 x different runes of level 2 to 6) + reward points`. It also picks the best line for each unlocked Remnant.

There is **no fixed "big ones last" rule**. Big Remnants usually end up late because later Remnants inherit more runes, and a bigger base multiplies them more. That also means the biggest one is not always the very last.

**Reward rush** changes step 1: rewards above the filter are lined up from most to least expensive, each kept only if it still fits in your explosives, and visited in that order. The rest is filled by score.

With more than 16 Remnants, only 16 are considered: first the already covered ones needed for their golden runes, then the ones still to be taken (most expensive rewards, then most runes).

## Known limits
- Made for **1920x1080** and the default in-game UI scale. Smaller windows are unreliable (see [Requirements](#requirements-set-up-the-game-first)), and nothing is read below 600 pixels of height.
- **English game client** only.
- Screen recognition can fail: in some cases the Detonator or the player is not found, and no route is generated.
- The number of Remnants shown can be wrong.
- Game patches can change the interface and break recognition. Without `logs\Client.txt` it keeps reading the whole screen and shows "No Client.txt".

## Build
With [w64devkit](https://github.com/skeeto/w64devkit) on the PATH, in the source folder:

```
sh montar.sh
```

It builds the program twice (standard and AVX2) into a single `ExpeditionOverlay.exe`, which picks the right one at start. No external libraries are needed. `gerar_modelos.py` and `gerar_receitas.py` are the scripts that generated some of the headers.

## License
Copyright (c) 2026 tudzli. Licensed under [PolyForm Strict 1.0.0](LICENSE.md). In short: you may use the app for personal and other noncommercial purposes. You may not redistribute or republish it, change it, make derived versions, or use it commercially. This summary does not replace the license text. Third-party parts and game assets keep their own terms (see [AVISOS.md](AVISOS.md)).

## Credits, third-party code and trademarks
Atlas rumour grades: [exphelper.net](https://exphelper.net). Path of Exile, its names and art belong to Grinding Gear Games. Recipe data comes from an MIT-licensed project, and the exe includes the MinGW-w64 runtime. See [AVISOS.md](AVISOS.md) and [THIRD-PARTY-MinGW-w64.txt](THIRD-PARTY-MinGW-w64.txt).
