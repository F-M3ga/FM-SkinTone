# FM-SkinTone 0.8.1

Change the skin of the player or one NPC while you play. Pick the character in the menu
(SKSE Menu Framework, section "FM-SkinTone"), move the sliders, done.

Game files are never changed. With **Keep** on (default), the settings of a character are stored in
the SKSE co-save of your save game and put back automatically after loading the save, a cell change
or an armor/hair/helmet change. Reset (or Keep off) forgets the character.

**Apply all / Apply body / Apply face**: change both, or only one part. Press Apply face again if the
head did not follow.

## 0.8.1

- Exact colour now aims at what the skin shader draws (texture mixed with the character's skin tint),
  so the picked colour is what you see before lighting. 0.8.0 matched the bare texture, which the
  shader then drew much lighter. The log shows each measurement ("Exact colour ...").
- Fix: gloss / shine size / rim / subsurface drifted further on every apply when another mod (or a
  shared material) changed them, because our own factor was applied twice.

## 0.8: texture by default, exact colours, smooth / sharp, safe saving

- **Texture mode is the default.** Shader mode is still there (fast, experimental) but can make the
  face too dark.
- **Exact colour** (texture mode): pick a colour (RGB, HSV or hex, like RaceMenu) and the mod
  measures the skin texture and makes its average exactly that colour. Palette colours with a hex
  code switch it on.
- **My palette** (`Palette.json`): add colours in game with the picker or a hex code, add the
  current skin colour, right-click a colour to rename, move or remove it. 0.7 favourites move in
  automatically. Comes with 11 starting colours (Taupe #876A62, Light taupe #9F847D,
  Porcelain pink #F9DBCF, Cool taupe #7D625D, Warm tan #B48372, Chestnut #7C5144,
  Ash taupe #98827D, Ivory #FDEBDE, Mauve taupe #816560, Soft taupe #7D635D, Cocoa taupe #82645D).
- **Smooth / Sharp** (texture mode): blur the skin texture for softer skin or sharpen it for more
  detail, with **Detail size**. **Shine follows smoothness** makes smooth skin shine softer.
- **My look in every save** (player): one button stores the player's look as a preset and assigns it,
  for every character you play or only for this character (by name). New games get it too.
- **Safe saving**: presets, palette and assignments are written to a temporary file first and
  swapped in, with a `.bak` of the previous version that is used when a file is damaged. The
  co-save stores every setting by name and checks each value when loading, so newer versions
  never misread older saves. An assigned preset is also copied into the save, so the look stays
  when the preset file goes missing. 0.7 saves are read and converted on the next save.
- Fix: crash when switching from texture to shader mode with "Face follows body" (0.7.1).

## Picking a character

- **Player**, **Console selection**, or click a name in the **Nearby** list (radius slider; 70 units is
  about 1 metre). The list shows `[preset X]`, `[kept]` or `[changed]` for characters the mod manages.

## Auto refresh

With **Auto refresh skins** on (default), every 1.5 s and right after clothes changes and OStim scene
events the mod checks the characters it manages (changed this session, Keep, or an assigned preset)
and puts their skin back when the game rebuilt it: undressing, scenes, race menu, transformations.

## Schlong / genitals (futa)

Tick **Include schlong / genitals** to recolour those meshes too (SOS, TNG, SPS ...). They are found by
mesh, node or texture names. Best in Texture mode. Off = they keep their own texture.

## 0.7: palette, material, makeup, compatibility

- **Colour palette**: recommended skin tones (porcelain to deep ebony) and your own **favourites**
  (`SKSE\Plugins\FM-SkinTone\Favourites.json`), for every character and save.
- **Shine size** (size and sharpness of the highlight), **Subsurface** (glow through the skin), Gloss,
  Gloss colour, Rim light.
- **Recolour makeup too (NPCs)**: off = makeup keeps its own colours; on = its colours follow the skin
  colour (brightness stays). The player's makeup is made in game and is never changed.
- **Compatibility**
  - RaceMenu / NiOverride overlays and SlaveTats (tattoos, makeup, blush, freckles, nails) are never touched.
  - When another mod changes tint, gloss, subsurface or rim after FM-SkinTone (survival cold/wet/dirt
    tints, NiOverride, transformations), its value becomes the new base, so both changes show.
  - When another mod puts its own skin texture on the body (skin swaps, vampire/werewolf, body change
    mods), texture mode recolours that texture from then on.
  - Every such case is written to `FM-SkinTone.log` ("Compatibility: ...").

## Two modes

**Shader (fast)** - changes the skin shader values (tint, glow, rim light, gloss).
Instant and light. The darkest it can go is limited by the skin texture.
"Face follows body" gives the face the body's colour maths (hides FaceGen makeup while on).

**Texture (strongest)** - reads the character's own skin textures (loose or from a BSA),
makes a recoloured copy in memory and shows that copy instead. Can go to true black,
keeps makeup and face detail, and has contrast and saturation controls.
- Each change takes a moment (the texture is rebuilt on a background thread).
- Uses extra video memory: roughly 20-90 MB per skin texture (body, hands, feet, head).
- "Match face to body" measures the body and the face as the skin shader draws them and evens
  out the face colour per channel, so there is no line at the neck. "Face tone/colour" fine-tune
  what is left. For NPCs the FaceGen tint file is used in the measurement; the player's face
  tint is made in game, so the body tint is used instead (fine-tune if needed).

**Opacity**: how much of the new skin colour shows (1 = full, 0 = original), for body and face.

## Preset assignments

Pick a preset and press **Assign to this character**: the player or that NPC always gets this
preset, in every save and after every load, cell change or armor change. Assignments are stored
in `Data\SKSE\Plugins\FM-SkinTone\Assignments.json` (with MO2: in overwrite), for example:

```json
{
  "version": 1,
  "assignments": [
    { "character": "player", "name": "Ryane", "preset": "Porcelain" },
    { "character": "MyFollowers.esp|0x000D62", "name": "Karin", "preset": "Ebony" }
  ]
}
```

Characters are stored by plugin and id, so a new load order does not break them. An NPC made in game
(id 0xFF...) is stored by its NPC record, so every copy of it gets the preset. An assigned preset wins
over Keep; slider changes on an assigned character last until the next load, unless you save them
to the preset.

## Presets

Saved as small text files in `Data\SKSE\Plugins\FM-SkinTone\Presets` (with MO2: in overwrite).
They are not tied to a save or a character: load one on anybody, in any save.

## Files

- `SKSE\Plugins\FM-SkinTone.dll`
- `SKSE\Plugins\FM-SkinTone\Palette.json`, `Assignments.json`, `Presets\*.ini` - made when you
  save something (with MO2: in overwrite), each with a `.bak` backup
- `textures\FM-SkinTone\slot00.dds ... slot63.dds` - tiny placeholders texture mode shows its
  recoloured skin through. Needed for texture mode.

## Limits

- Player or one selected NPC at a time (each keeps its changes until the game reloads its 3D).
- Up to 64 changed skin textures in total in texture mode; "Reset to original" frees them.
- Skins with a custom shader setup may not be found.
- Requires SKSE, Address Library and SKSE Menu Framework.
