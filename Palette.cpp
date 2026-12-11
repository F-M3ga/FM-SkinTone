#include "Palette.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>

namespace FMST::Palette
{
	namespace
	{
		namespace fs = std::filesystem;
		using json = nlohmann::json;

		std::vector<Swatch> g_favourites;
		bool g_loaded{ false };

		fs::path File()
		{
			return fs::path("Data") / "SKSE" / "Plugins" / "FM-SkinTone" / "Favourites.json";
		}

		void LoadOnce()
		{
			if (g_loaded) {
				return;
			}
			g_loaded = true;
			std::ifstream in(File());
			if (!in) {
				return;
			}
			try {
				const auto root = json::parse(in);
				for (auto& item : root.value("favourites", json::array())) {
					Swatch s;
					s.name = item.value("name", "Favourite");
					s.tone = std::clamp(item.value("tone", 1.0f), 0.0f, 2.0f);
					auto c = item.value("color", std::vector<float>{ 1.0f, 1.0f, 1.0f });
					for (int i = 0; i < 3 && i < static_cast<int>(c.size()); ++i) {
						s.color[i] = std::clamp(c[i], 0.0f, 2.0f);
					}
					g_favourites.push_back(s);
				}
			} catch (const std::exception& e) {
				logger::error("Favourites.json could not be read: {}", e.what());
			}
		}

		bool Save(std::string& a_message)
		{
			json root;
			root["version"] = 1;
			root["favourites"] = json::array();
			for (auto& s : g_favourites) {
				root["favourites"].push_back({ { "name", s.name }, { "tone", s.tone }, { "color", { s.color[0], s.color[1], s.color[2] } } });
			}
			std::error_code ec;
			fs::create_directories(File().parent_path(), ec);
			std::ofstream out(File(), std::ios::trunc);
			if (!out) {
				a_message = "Could not write Favourites.json.";
				return false;
			}
			out << root.dump(2) << '\n';
			return true;
		}
	}

	const std::vector<Swatch>& Recommended()
	{
		// tone + colour multipliers for an average light skin texture, light to deep
		static const std::vector<Swatch> list{
			{ "Porcelain", 1.15f, { 1.00f, 0.97f, 0.96f } },
			{ "Fair", 1.05f, { 1.00f, 0.96f, 0.92f } },
			{ "Light (unchanged)", 1.00f, { 1.00f, 1.00f, 1.00f } },
			{ "Warm beige", 0.92f, { 1.00f, 0.92f, 0.82f } },
			{ "Olive", 0.82f, { 0.95f, 0.93f, 0.78f } },
			{ "Tan", 0.72f, { 1.00f, 0.86f, 0.70f } },
			{ "Caramel", 0.60f, { 1.00f, 0.80f, 0.62f } },
			{ "Brown", 0.46f, { 0.96f, 0.76f, 0.60f } },
			{ "Dark brown", 0.32f, { 0.92f, 0.74f, 0.60f } },
			{ "Deep ebony", 0.18f, { 0.86f, 0.74f, 0.68f } },
			{ "Blue-black", 0.12f, { 0.82f, 0.82f, 0.92f } },
			{ "Ashen grey", 0.80f, { 0.85f, 0.88f, 0.92f } },
		};
		return list;
	}

	std::vector<Swatch> Favourites()
	{
		LoadOnce();
		return g_favourites;
	}

	bool AddFavourite(const Swatch& a_swatch, std::string& a_message)
	{
		LoadOnce();
		g_favourites.push_back(a_swatch);
		if (!Save(a_message)) {
			return false;
		}
		a_message = "Added to favourites.";
		return true;
	}

	bool RemoveFavourite(std::size_t a_index, std::string& a_message)
	{
		LoadOnce();
		if (a_index >= g_favourites.size()) {
			return false;
		}
		g_favourites.erase(g_favourites.begin() + static_cast<std::ptrdiff_t>(a_index));
		if (!Save(a_message)) {
			return false;
		}
		a_message = "Removed from favourites.";
		return true;
	}

	void Preview(const Swatch& a_swatch, float a_out[3])
	{
		static constexpr float kBase[3]{ 0.86f, 0.70f, 0.60f };  // an average light skin
		for (int c = 0; c < 3; ++c) {
			const float b = std::clamp(kBase[c] * a_swatch.tone * a_swatch.color[c], 0.0f, 1.0f);
			a_out[c] = b;
		}
	}
}
