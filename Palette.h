#pragma once

// Skin colour palette: recommended tones and your own favourites (Favourites.json).
namespace FMST::Palette
{
	struct Swatch
	{
		std::string name;
		float tone{ 1.0f };
		float color[3]{ 1.0f, 1.0f, 1.0f };
	};

	const std::vector<Swatch>& Recommended();

	// menu thread
	std::vector<Swatch> Favourites();
	bool AddFavourite(const Swatch& a_swatch, std::string& a_message);
	bool RemoveFavourite(std::size_t a_index, std::string& a_message);

	// an approximate preview of what the swatch looks like on an average light skin texture
	void Preview(const Swatch& a_swatch, float a_out[3]);
}
