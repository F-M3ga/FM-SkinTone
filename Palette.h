#pragma once

// Skin colour palette: recommended tones and your own palette (Palette.json).
// A swatch is either a picked colour (RGB, like a colour picker shows it) or a tone + colour
// multiplier. A picked colour is used exactly in texture mode ("Exact colour") and is turned
// into tone + colour for shader mode.
namespace FMST::Palette
{
	struct Swatch
	{
		std::string name;
		float tone{ 1.0f };
		float color[3]{ 1.0f, 1.0f, 1.0f };
		bool hasRgb{ false };
		float rgb[3]{ 1.0f, 1.0f, 1.0f };  // 0..1
	};

	const std::vector<Swatch>& Recommended();      // skin
	const std::vector<Swatch>& RecommendedHair();  // natural hair colours (picked colours)

	// a picked colour as a swatch (tone + colour filled in for shader mode)
	Swatch FromRgb(const std::string& a_name, const float a_rgb[3]);
	std::string Hex(const float a_rgb[3]);                        // "876A62"
	bool ParseHex(const std::string& a_text, float a_rgb[3]);     // "#876A62", "876a62" or "876A62"

	// menu thread: your own palette
	std::vector<Swatch> Mine();
	bool Add(const Swatch& a_swatch, std::string& a_message);
	bool Remove(std::size_t a_index, std::string& a_message);
	bool Rename(std::size_t a_index, const std::string& a_name, std::string& a_message);
	bool Move(std::size_t a_index, int a_by, std::string& a_message);  // -1 earlier, +1 later
	bool Replace(std::size_t a_index, const Swatch& a_swatch, std::string& a_message);

	// what the swatch looks like (a picked colour exactly; a tone on an average light skin texture)
	void Preview(const Swatch& a_swatch, float a_out[3]);
}
