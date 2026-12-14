# Camera settings page (START menu)

Adds a "Camera" page to the START menu of MH4U USA v1.1 and stores its settings on the SD card.
Works alone and together with MH4GMods.3gx.

| File | Contents |
|---|---|
| `cfg.h` | `CamCfg` at `0x0111D130`, shared with the camera core; `cfg_ensure/save/defaults` |
| `cfg.c` | `sdmc:/mh4u-analog-camera/config.bin` through raw fs:USER IPC |
| `menu.c` | the page: paging, rows, drawing |
| `hooks.txt` | patched words |

## Paging

Order: 1, 2, (Mod, when the plugin is present), Camera. Left from page 1 goes to Camera; right from Camera
goes to page 1. It opens on the title bar, where left/right change page. Down or A enters the rows, where
left/right change a value, A toggles/advances/resets and B returns to the title bar. B there closes the
menu. START always closes it. Changes apply at once and are written on leaving the page or menu.

- `menu_input` replaces the only call to the game's page list (`0x5F6C64`). The plugin hooks the inside
  of that function, so it runs unchanged whenever Camera is closed.
- A wrap to page 1 by "right" means the last page was passed, whoever owned it: Camera opens there.
- "Left" from Camera selects page 2 and feeds the list a "right": the plugin opens Mod. Without the
  plugin the list wraps to page 1, and page 2 is selected instead.
- While open, the menu's page index is 2, a value both the game and the plugin ignore.
- `menu_count` wraps the sprintf of the page total (+1). The plugin prints a fixed "3" on its own page
  every frame; `recount` corrects it after the plugin has drawn.

Text uses the menu's own nodes. Values and title borrow two text groups (15 and 12) of other submenus;
the game re-applies a visibility mask (layout + 0x50) each frame, so their bits are set there too.
`dress(0)` gives them back. Closing with START unloads the layout first, so `owed` postpones that to the
next opening; without it Hunter's Notes > Hunter Info is displaced.

## Hooks

| Address | Was | Now |
|---|---|---|
| `0x62466C` | `bl 0x5ECF38` (START menu, each frame) | `bl menu_update` |
| `0x5ED430` | `bl 0x5F6C64` (page list) | `bl menu_input` |
| `0x608064` | `bl sprintf` (page total) | `bl menu_count` |

None is verified by the plugin, nor follows one of its hooks.

## Caves

The game contains 12 identical copies of a 1632-byte std::map helper and 12 of a 1628-byte one. The first
word of a copy is replaced by a branch to an identical twin; the rest of that copy is then unreachable.

| Copy | Twin | Section | Used / free for use |
|---|---|---|---|
| `0xDC5B60` | `0xDC5104` | `.cave1` at `0xDC5B64` | 1568 / 1628 |
| `0xDC66E8` | `0xDC5104` | `.cave2` at `0xDC66EC` | 1472 / 1628 |
| `0xDCF318` | `0xDC5104` | `.cave3` at `0xDCF31C` (constants) | 743 / 1628 |
| `0xDD9170` | `0xDC5104` | `.cave4` at `0xDD9174` | 1612 / 1628 |

Checked for each copy: every instruction and branch target equals the twin's; no branch, literal load or
pointer (game or plugin image) reaches its interior; it is entered only by `bl` to the first word; no word
is verified by the plugin. Script: `work/menu/dupproof.py`.

Same proof, unused: `0xDD09C0 0xDD4934 0xDD9B88 0xDDC6D8 0xDDE7AC 0xDDF42C`, twin `0xDC7CA4`,
1624 bytes each after the first word.

RAM: `0x0111D200`, 8 bytes.

## Build

`-Os -marm -march=armv6k -mtune=mpcore -mfloat-abi=hard -mfpu=vfpv2 -ffreestanding -fno-builtin -fno-common
-fomit-frame-pointer -fno-jump-tables -fno-tree-loop-distribute-patterns`, no libgcc.
Link `.caveN.text` and `.caveN.rodata` into cave N, and all plain `.rodata*` (string literals) into cave 3.

## Limits

- The "Response curve" row reads "Stick Curve", to leave room for its value.
- Eight of ten rows show at once; the list scrolls and has no scroll marks.
- The game's exheader does not request SD access. Azahar does not check; a console needs Luma's service
  access patches. If the file cannot be opened, settings still work until power-off.
- Menu text is English only.
