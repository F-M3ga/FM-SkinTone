# FMPostRacemenu 0.1

Skin **and hair** colours for the player and any NPC, after RaceMenu. Built on FM-SkinTone 0.8.1
(same features), plus hair and a clean hand-off with RaceMenu. Game files are never changed.

Requires SKSE, Address Library and SKSE Menu Framework. Menu: SKSE Menu Framework → FMPostRacemenu → Skin & Hair.

**Use FMPostRacemenu or FM-SkinTone, not both:** both recolour the same skin. The menu warns when both are loaded.

## Skin (as in FM-SkinTone 0.8.1)

- Texture mode (default, recommended) and shader mode (fast, experimental).
- Exact colour: the skin as the skin shader draws it gets exactly the colour you pick.
- Skin tone, colour, contrast, saturation, opacity, smooth / sharp, face matching, makeup recolour,
  subsurface, rim light, gloss, gloss colour, shine size, genitals (futa).
- Palette (`Palette.json`): FM-SkinTone's palette is copied in on the first start, otherwise it starts
  with 11 colours. Add colours in game (picker or hex), right-click to rename / move / remove.
- Presets, assignments, Keep, "My look in every save" (every character or only this one).
- Safe saving (temporary file + `.bak`), every setting checked when loading.

## Hair (new)

Everything with the game's hair shader: hair, brows, beards, wigs (also SMP hair).

- **Shader mode** changes the hair colour (tint). Light and instant.
- **Texture mode** recolours the hair texture, like the skin: tone, colour, contrast, saturation,
  opacity, smooth / sharp.
- **Exact hair colour**: texture mode measures the hair texture and makes the hair as the game draws
  it exactly your colour (before light). Shader mode gets close (it cannot measure the texture).
- Hair palette with 16 natural hair colours, and your own palette.
- Hair gloss, gloss colour, shine size.
- **Brows follow the hair** and **Beard follows the hair** (off: they keep their own colour).
  Found by the mesh, node or texture name ("brow", "beard", "mustache", ...).
- **Apply hair** changes only the hair. Presets, Keep and My look include the hair.

## RaceMenu

The mod never changes the player while RaceMenu (showracemenu, character creation) is open.

Settings → **RaceMenu takes over the player** (on by default):
- **On:** when RaceMenu opens, the player gets the original colours back and the player's settings
  here are reset to default, so RaceMenu shows and saves its own colours. The mod then leaves the
  player alone in that save (also Keep and My look) until you apply something to the player here
  again (or press a My look button). This is stored in the save.
- **Off:** the player is only left alone while RaceMenu is open; afterwards this mod's colours come back.

NPCs are not affected by RaceMenu.

## Files

- `SKSE\Plugins\FMPostRacemenu.dll`
- `textures\FMPostRacemenu\slot00.dds` ... (texture mode slots)
- `SKSE\Plugins\FMPostRacemenu\Settings.ini`, `Palette.json`, `Assignments.json`, `Presets\*.ini` -
  made when you save something (with MO2: in overwrite), each with a `.bak` backup
- Log: `Documents\My Games\Skyrim Special Edition\SKSE\FMPostRacemenu.log`
