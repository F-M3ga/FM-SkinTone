#pragma once

// FM-SkinTone: changes the skin of one character while the game runs.
// Nothing is written to the save or to game files: a new load, a cell change or new armor on
// the body brings the original skin back. Only presets are files, and only when you save one.
namespace FMST
{
	enum Mode : int
	{
		kShaderMode = 0,   // changes the skin shader values (fast, light)
		kTextureMode = 1,  // makes a recoloured copy of the skin textures in memory (strongest, true black possible)
	};

	struct Values
	{
		int mode{ kShaderMode };

		// both modes
		float tone{ 1.0f };                  // 0 = darkest, 1 = unchanged, 2 = lighter
		float color[3]{ 1.0f, 1.0f, 1.0f };  // multiplies the skin colour

		// texture mode
		float contrast{ 1.0f };    // >1 deepens the dark parts
		float saturation{ 1.0f };  // 0 = grey, 1 = unchanged

		// face
		float faceTone{ 1.0f };                  // extra tone for the face only (fixes a neck seam)
		float faceColor[3]{ 1.0f, 1.0f, 1.0f };  // extra colour for the face only
		bool faceFollows{ true };                // shader mode: the face uses the body's tint maths
		bool autoMatch{ true };                  // texture mode: measure and match the face to the body
		float matchStrength{ 1.0f };

		// light (both modes)
		float warmth{ 1.0f };  // soft lighting (the warm, brownish glow through the skin)
		float rim{ 1.0f };     // rim light around the edges of the body
		float gloss{ 1.0f };   // specular shine
		float glossColor[3]{ 1.0f, 1.0f, 1.0f };
	};

	struct Target
	{
		RE::FormID id{ 0 };
		std::string name;
	};

	// all of these may be called from the menu (render) thread: the game work runs as an SKSE task
	void PickPlayer();
	void PickConsole();
	Target GetTarget();

	Values GetValues(RE::FormID a_id);
	void SetValues(RE::FormID a_id, const Values& a_values);

	void Apply();  // apply the target's values
	void Reset();  // put the target's original skin back

	std::string Status();
}
