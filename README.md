<p align="center">
  <b>⊱ ──────── ✦ ──────── ⊰</b>
</p>

<h1 align="center">S I L K D E B U G</h1>

<p align="center"><i>A needle-sharp debug and practice menu for Hollow Knight: Silksong on Nintendo Switch/Switch 2,<br>
woven straight into the game's own menus.</i></p>

<p align="center">
  <b>⊱ ──────── ✦ ──────── ⊰</b>
</p>

> *Far below the Citadel, past the bells and the thread-choked halls, a hunter keeps a second inventory.
> It holds no tools and no relics; only the threads that hold Pharloom together, and the means to pull them.*

---

## ✦ What it is

SilkDebug is an [exlaunch](https://github.com/shadowninja108/exlaunch) module for **Hollow Knight: Silksong** on Switch/Switch 2.
There is no floating window or overlay menu. Everything lives inside the game's own UI:

- A fourth option in the **pause menu**, *Enable Menu / Disable Menu*.
- When enabled, a new **SilkDebug** page in the inventory, sitting beside the Inventory, Crest, Tasks, Journal and Map pages, with its own icon.
- Every cheat, tool and setting is a row on that page, navigated with the game's own cursor.

It is a port of the PC [Silksong.DebugMod](https://github.com/hk-speedrunning/Silksong.DebugMod), extended with Switch-only extras.

---

## ✦ The threads you may pull

| Page | What's woven in |
|---|---|
| **Cheats** | Invincibility · Infinite HP · Infinite silk · Infinite tools · Infinite jump · Noclip · Disable hero collider · Kill all enemies |
| **Masks & Spools** | Give or take masks, mask shards, spools and spool fragments · Add or take health and silk · Add lifeblood |
| **Skills** | Swift Step · Cling Grip · Clawline · Silk Soar · Needle Strike · Needolin · Drifter's Cloak · Faydown Cloak · Beastling Call · Elegy of the Deep · *or every skill at once* |
| **Tools & Crests** | Unlock all tools and crests · Craft or refill tools · Change equipment anywhere · Cursed and cloakless states |
| **Upgrades** | Needle damage · Silk hearts · Tool pouch · Crafting kit · All fast travel · All maps · **Set maps** · **Map icons** · **100% checklist** |
| **World** | **Respawn bosses** · **Reset arenas** · **Bellway stations** · **Ventrica stations** · **Keys & quills** · **Key items** |
| **Consumables** | Rosaries and shell shards |
| **Extras** | Moon jump · One-hit kill · Run speed · +9999 rosaries and shards |
| **Time** | Freeze · Advance one frame · Timescale up and down · Force pause |
| **Visual** | The game's hitbox view · Enemy HP bars · Info panel · Hide HUD, hero, light or vignette · Camera zoom, shake and follow |
| **Misc** | Set a hazard respawn here · Hazard respawn · Break cocoon · Act 3 world · Reset all cheats |
| **Dev Menus** | Team Cherry's own cheat and debug menus, left in the game and reachable again |

### ⟡ Set maps
Lock or unlock **each of the 28 maps on its own**, plus the Quill. Keep the ones you bought, take back the ones you didn't, or reveal a single region.

### ⟡ Map icons
Show or hide each kind of pin Shakra sells: benches, Bellways, Ventrica, vendors, hot springs, your cocoon, every flea region and the marker types.
SilkDebug adds two kinds of its own: **mask shard** and **spool fragment** locations, drawn with the inventory's own ancient mask and spool.
Each one fades from the map the moment you collect it.

### ⟡ 100% checklist
Every thread the game counts toward your completion, checked against your save: masks, spools, silk hearts, needle, pouch and kit upgrades, every ability, every crest and every tool, each line worth its 1%.
The total matches the percentage your save file records, and it keeps counting past 100% as new content arrives.

### ⟡ World
Set Pharloom's fights and roads the way you want them, one row at a time:

- **Respawn bosses:** 37 bosses, each marked *Beaten* or *Waiting*. Bring a beaten boss back to fight again, or mark one as beaten to pass it by. Where a boss's arena keeps its own record, that is reset too.
- **Reset arenas:** 37 locked-room battles, from Hunter's March to Weavenest Atla. Reset a cleared one and its doors will close on you again.
- **Bellway stations:** open or close each of the 11 stations the Bell Beast can carry you to. Bone Bottom is always open.
- **Ventrica stations:** open or close each of the Citadel's 6 tube stations.
- **Keys & quills:** give or take every key, from Simple Keys and the Architect's Key to Craw Summons and the three Slab keys, and switch between the white, red and purple quills.
- **Key items:** 55 quest items, hearts, mementos and materials, named exactly as the game names them in your language.

Bosses and arenas change the next time you enter their room. This covers what the PC DebugMod still has on its roadmap: respawning bosses and arenas, giving specific keys and items, and Bellway and Ventrica access.

---
## ✦ Requirements

- A Nintendo Switch/Switch 2 running **Atmosphère** or KaiHen custom firmware.
- **Hollow Knight: Silksong v1.0.30000.** SilkDebug checks the game's code when it starts. On any other version it leaves the game untouched and writes why to its log.

> *A needle forged for one lock will not turn in another.*
> Support for the December DLC update will follow its release.

---

## ✦ Installation

1. Download the latest release.
2. Copy its `atmosphere` folder to the root of your SD card, merging with what is there. You should end up with:

```
sd:/atmosphere/contents/010013C00E930000/exefs/
├── main.npdm
└── subsdk9
```

3. Launch the game.

**To remove it,** delete those two files.

> ⚠ Back up your saves before you begin. Some threads, once pulled, change your save file: unlocking maps, granting skills and items, respawning bosses, opening stations.

---

## ✦ Finding your way

| | |
|---|---|
| **Pause menu → Enable Menu** | Weaves the SilkDebug page into your inventory (*Disable Menu* removes it again) |
| **−** then **L / R** | Open the inventory and turn to the SilkDebug page |
| **D-pad ↑ ↓** | Move through the rows |
| **D-pad ← →** | Change page (category) |
| **A** | Use the highlighted row, or toggle it |
| **A** on a list row (*Set maps*, *Map icons*, *100% checklist* or any **World** row) | Opens its list in the middle of the page. **→** enters it, **←** returns, **A** again closes it |
| **ZL + R3** | Opens Team Cherry's own cheat menu, once *"ZL+R3 opens Team Cherry cheat menu"* is enabled under **Dev Menus** |

The right-hand panel describes whatever the cursor rests on.

---

## ✦ What it leaves on your SD card

```
sd:/config/silksong-debugmod/
├── settings.ini    your toggles, menu state and button binds
├── boot.log        what SilkDebug did at start-up; send this with any bug report
└── tab_icon.png    optional: your own icon for the SilkDebug page (white on transparent)
```

Button binds can be added to `settings.ini` to fire any action without opening the menu.

---

## ✦ When the thread snaps

- **No *Enable Menu* in the pause menu.** Check that both files are in the right folder and that your game is v1.0.30000. `boot.log` says whether SilkDebug loaded and why it held back.
- **The game updated.** SilkDebug will stand aside until a matching release is out.
- **Anything else.** Open an issue and attach `boot.log`.

---
## ✦ Credits

- **[exlaunch](https://github.com/shadowninja108/exlaunch)** by shadowninja108: the loom everything is woven on (GPLv2).
- **[scarlet-exlaunch-base](https://github.com/craftyboss/scarlet-exlaunch-base)** by CraftyBoss and **[Luminescent_ExLaunch](https://github.com/TeamLumi/Luminescent_ExLaunch)** by Team Lumi: the shared layer and Dear ImGui over NVN.
- **[Silksong.DebugMod](https://github.com/hk-speedrunning/Silksong.DebugMod)** by the hk-speedrunning community: the PC mod whose features this ports (MIT).
- **[Dear ImGui](https://github.com/ocornut/imgui)** by Omar Cornut (MIT).
- **New functions coding** by Arch9SK7
- **Obfuscation** by Bidzilla


Disclaimer: This README was cleaned up and stylized by gemini (sorry i know AI is bad, im just bad with readme's)
---

<p align="center"><sub>
SilkDebug is an unofficial fan project. It is not affiliated with or endorsed by Team Cherry or Nintendo.<br>
Hollow Knight: Silksong is © Team Cherry. No game files are included or distributed. Use it at your own risk, on a game you own.
</sub></p>

<p align="center"><b>⊱ ──────── ✦ ──────── ⊰</b></p>
