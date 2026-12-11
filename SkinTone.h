#pragma once

// FM-SkinTone: changes the skin shader values of one character while the game runs.
// Nothing is written to the save or to any file: a new load, a cell change or new
// armor on the body brings the original skin back.
namespace FMST
{
	struct Values
	{
		float tone{ 1.0f };    // skin tint: 0 = darkest the texture allows, 1 = unchanged, 2 = lighter
		float warmth{ 1.0f };  // soft lighting (the warm, brownish glow through the skin)
		float rim{ 1.0f };     // rim light around the edges of the body
		float gloss{ 1.0f };   // specular shine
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
	void Reset();  // put the target's original skin values back

	std::string Status();
}
