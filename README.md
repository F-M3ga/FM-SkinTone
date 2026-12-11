# FM-SkinTone 0.3

Change the skin of the player or one NPC while you play. Pick the character in the menu
(SKSE Menu Framework, section "FM-SkinTone"), move the sliders, done.

Nothing is written to your save or to game files. After loading a save, a cell change or new
armor on the body, the skin is back to normal. Presets are the only files: you save them yourself.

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

## Presets

Saved as small text files in `Data\SKSE\Plugins\FM-SkinTone\Presets` (with MO2: in overwrite).
They are not tied to a save or a character: load one on anybody, in any save.

## Files

- `SKSE\Plugins\FM-SkinTone.dll`
- `textures\FM-SkinTone\slot00.dds ... slot63.dds` - tiny placeholders texture mode shows its
  recoloured skin through. Needed for texture mode.

## Limits

- Player or one selected NPC at a time (each keeps its changes until the game reloads its 3D).
- Up to 64 changed skin textures in total in texture mode; "Reset to original" frees them.
- Skins with a custom shader setup may not be found.
- Requires SKSE, Address Library and SKSE Menu Framework.
