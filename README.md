# FM-SkinTone 0.1 (test version)

Make the skin of the player or one selected NPC darker or lighter in game, without touching textures.

- Menu: SKSE Menu Framework > FM-SkinTone > Skin Tone
- Pick "Player" or "Console selection" (open the console, click an NPC, close the console)
- Sliders: Skin tone, Warmth (the glow that makes dark skin look brown), Rim light, Gloss
- Nothing is saved. After loading a save, a cell change or new armor the skin is normal again.
- Works with ENB, Community/Open Shaders and vanilla: it only changes the game's own skin shader values.

Limits of this test version
- The face colour comes from FaceGen and does not change. Warmth, rim light and gloss do work on the face.
- "Skin tone 0" is the darkest the skin texture allows (the shader multiplies the texture), not pure black.

Requires: SKSE, SKSE Menu Framework, Address Library. Log: Documents/My Games/Skyrim Special Edition/SKSE/FM-SkinTone.log
