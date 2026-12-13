#include "Palette.h"
#include "SafeFile.h"

#include <nlohmann/json.hpp>

#include <filesystem>

namespace FMST::Palette
{
	namespace
	{
		namespace fs = std::filesystem;
		using json = nlohmann::json;

		std::vector<Swatch> g_mine;
		bool g_loaded{ false };

		static constexpr float kBase[3]{ 0.86f, 0.70f, 0.60f };  // an average light skin texture

		// version of the built-in colours put into your palette once (so deleting one is final)
		constexpr int kSeedVersion = 1;

		struct Seed
		{
			const char* name;
			const char* hex;
		};
		// the colours picked for this mod's first palette (0.8)
		constexpr Seed kSeeds[]{
			{ "Taupe", "876A62" },
			{ "Light taupe", "9F847D" },
			{ "Porcelain pink", "F9DBCF" },
			{ "Cool taupe", "7D625D" },
			{ "Warm tan", "B48372" },
			{ "Chestnut", "7C5144" },
			{ "Ash taupe", "98827D" },
			{ "Ivory", "FDEBDE" },
			{ "Mauve taupe", "816560" },
			{ "Soft taupe", "7D635D" },
			{ "Cocoa taupe", "82645D" },
		};

		fs::path File()
		{
			return fs::path("Data") / "SKSE" / "Plugins" / "FMPostRacemenu" / "Palette.json";
		}

		// FM-SkinTone's palette (this mod is its successor): copied in on the first start
		fs::path SkinTonePalette()
		{
			return fs::path("Data") / "SKSE" / "Plugins" / "FM-SkinTone" / "Palette.json";
		}

		float Num(const json& a_item, const char* a_key, float a_default, float a_lo, float a_hi)
		{
			const auto it = a_item.find(a_key);
			if (it == a_item.end() || !it->is_number()) {
				return a_default;
			}
			const float x = it->get<float>();
			return std::isfinite(x) ? std::clamp(x, a_lo, a_hi) : a_default;
		}

		Swatch FromJson(const json& a_item)
		{
			Swatch s;
			s.name = a_item.value("name", std::string("Colour"));
			if (a_item.contains("hex") && a_item["hex"].is_string()) {
				float rgb[3];
				if (ParseHex(a_item["hex"].get<std::string>(), rgb)) {
					auto made = FromRgb(s.name, rgb);
					return made;
				}
			}
			s.tone = Num(a_item, "tone", 1.0f, 0.0f, 3.0f);
			if (a_item.contains("color") && a_item["color"].is_array()) {
				const auto& c = a_item["color"];
				for (int i = 0; i < 3 && i < static_cast<int>(c.size()); ++i) {
					if (c[i].is_number()) {
						const float x = c[i].get<float>();
						s.color[i] = std::isfinite(x) ? std::clamp(x, 0.0f, 2.0f) : 1.0f;
					}
				}
			}
			return s;
		}

		json ToJson(const Swatch& a_s)
		{
			json item{ { "name", a_s.name } };
			if (a_s.hasRgb) {
				item["hex"] = "#" + Hex(a_s.rgb);
			} else {
				item["tone"] = a_s.tone;
				item["color"] = { a_s.color[0], a_s.color[1], a_s.color[2] };
			}
			return item;
		}

		bool SaveFile(std::string& a_message)
		{
			json root;
			root["version"] = 1;
			root["seeded"] = kSeedVersion;
			root["colours"] = json::array();
			for (auto& s : g_mine) {
				root["colours"].push_back(ToJson(s));
			}
			return SafeFile::Write(File(), root.dump(2) + "\n", a_message);
		}

		void LoadOnce()
		{
			if (g_loaded) {
				return;
			}
			g_loaded = true;
			int seeded = 0;
			const auto valid = [](const std::string& a_text) { return json::accept(a_text); };
			if (auto text = SafeFile::Read(File(), valid)) {
				try {
					const auto root = json::parse(*text);
					seeded = root.value("seeded", 0);
					for (auto& item : root.value("colours", json::array())) {
						g_mine.push_back(FromJson(item));
					}
				} catch (const std::exception& e) {
					logger::error("Palette.json could not be read: {}", e.what());
				}
			} else if (auto old = SafeFile::Read(SkinTonePalette(), valid)) {
				try {
					const auto root = json::parse(*old);
					for (auto& item : root.value("colours", json::array())) {
						g_mine.push_back(FromJson(item));
					}
					logger::info("Copied {} colour(s) from FM-SkinTone's palette", g_mine.size());
				} catch (const std::exception& e) {
					logger::error("FM-SkinTone's Palette.json could not be read: {}", e.what());
				}
			}
			if (seeded < kSeedVersion) {
				for (auto& seed : kSeeds) {
					float rgb[3];
					if (!ParseHex(seed.hex, rgb)) {
						continue;
					}
					const bool have = std::ranges::any_of(g_mine, [&](const Swatch& a_s) { return a_s.hasRgb && Hex(a_s.rgb) == seed.hex; });
					if (!have) {
						g_mine.push_back(FromRgb(seed.name, rgb));
					}
				}
				std::string msg;
				if (!SaveFile(msg)) {
					logger::warn("{}", msg);
				}
			}
		}
	}

	const std::vector<Swatch>& Recommended()
	{
		// tone + colour multipliers for an average light skin texture, light to deep
		auto make = [](const char* a_name, float a_tone, float a_r, float a_g, float a_b) {
			Swatch s;
			s.name = a_name;
			s.tone = a_tone;
			s.color[0] = a_r;
			s.color[1] = a_g;
			s.color[2] = a_b;
			return s;
		};
		static const std::vector<Swatch> list{
			make("Porcelain", 1.15f, 1.00f, 0.97f, 0.96f),
			make("Fair", 1.05f, 1.00f, 0.96f, 0.92f),
			make("Light (unchanged)", 1.00f, 1.00f, 1.00f, 1.00f),
			make("Warm beige", 0.92f, 1.00f, 0.92f, 0.82f),
			make("Olive", 0.82f, 0.95f, 0.93f, 0.78f),
			make("Tan", 0.72f, 1.00f, 0.86f, 0.70f),
			make("Caramel", 0.60f, 1.00f, 0.80f, 0.62f),
			make("Brown", 0.46f, 0.96f, 0.76f, 0.60f),
			make("Dark brown", 0.32f, 0.92f, 0.74f, 0.60f),
			make("Deep ebony", 0.18f, 0.86f, 0.74f, 0.68f),
			make("Blue-black", 0.12f, 0.82f, 0.82f, 0.92f),
			make("Ashen grey", 0.80f, 0.85f, 0.88f, 0.92f),
		};
		return list;
	}

	const std::vector<Swatch>& RecommendedHair()
	{
		static const std::vector<Swatch> list = [] {
			const std::pair<const char*, const char*> colours[]{
				{ "Black", "1C1A1A" }, { "Soft black", "2B2422" }, { "Dark brown", "3B2A22" }, { "Medium brown", "5A3E2E" },
				{ "Chestnut", "6E3B26" }, { "Auburn", "7E3420" }, { "Copper", "A0522D" }, { "Ginger", "B5652F" },
				{ "Strawberry blonde", "C88E6B" }, { "Honey blonde", "B98A55" }, { "Golden blonde", "D2B27A" }, { "Platinum", "E6DCC8" },
				{ "Ash blonde", "A89F8C" }, { "Ash grey", "8A8A88" }, { "Silver", "C0C0C0" }, { "White", "EDEDED" },
			};
			std::vector<Swatch> out;
			for (auto& [name, hex] : colours) {
				float rgb[3];
				if (ParseHex(hex, rgb)) {
					out.push_back(FromRgb(name, rgb));
				}
			}
			return out;
		}();
		return list;
	}

	Swatch FromRgb(const std::string& a_name, const float a_rgb[3])
	{
		Swatch s;
		s.name = a_name;
		s.hasRgb = true;
		float m[3];
		for (int c = 0; c < 3; ++c) {
			s.rgb[c] = std::clamp(a_rgb[c], 0.0f, 1.0f);
			m[c] = s.rgb[c] / kBase[c];
		}
		// tone = the largest multiplier, colour = the rest, so tone x colour x the average skin = the picked colour
		s.tone = std::clamp(std::max({ m[0], m[1], m[2] }), 0.0f, 3.0f);
		for (int c = 0; c < 3; ++c) {
			s.color[c] = s.tone > 0.001f ? std::clamp(m[c] / s.tone, 0.0f, 2.0f) : 1.0f;
		}
		return s;
	}

	std::string Hex(const float a_rgb[3])
	{
		auto b = [](float a_v) { return static_cast<int>(std::clamp(a_v, 0.0f, 1.0f) * 255.0f + 0.5f); };
		return std::format("{:02X}{:02X}{:02X}", b(a_rgb[0]), b(a_rgb[1]), b(a_rgb[2]));
	}

	bool ParseHex(const std::string& a_text, float a_rgb[3])
	{
		std::string t;
		for (char c : a_text) {
			if (c != '#' && c != ' ') {
				t.push_back(c);
			}
		}
		if (t.size() != 6 || !std::ranges::all_of(t, [](unsigned char c) { return std::isxdigit(c) != 0; })) {
			return false;
		}
		for (int c = 0; c < 3; ++c) {
			a_rgb[c] = static_cast<float>(std::stoi(t.substr(c * 2, 2), nullptr, 16)) / 255.0f;
		}
		return true;
	}

	std::vector<Swatch> Mine()
	{
		LoadOnce();
		return g_mine;
	}

	bool Add(const Swatch& a_swatch, std::string& a_message)
	{
		LoadOnce();
		if (g_mine.size() >= 200) {
			a_message = "The palette is full (200 colours). Remove some first.";
			return false;
		}
		g_mine.push_back(a_swatch);
		if (!SaveFile(a_message)) {
			g_mine.pop_back();
			return false;
		}
		a_message = "Added \"" + a_swatch.name + "\" to your palette.";
		return true;
	}

	bool Remove(std::size_t a_index, std::string& a_message)
	{
		LoadOnce();
		if (a_index >= g_mine.size()) {
			return false;
		}
		const auto removed = g_mine[a_index];
		g_mine.erase(g_mine.begin() + static_cast<std::ptrdiff_t>(a_index));
		if (!SaveFile(a_message)) {
			g_mine.insert(g_mine.begin() + static_cast<std::ptrdiff_t>(a_index), removed);
			return false;
		}
		a_message = "Removed \"" + removed.name + "\".";
		return true;
	}

	bool Rename(std::size_t a_index, const std::string& a_name, std::string& a_message)
	{
		LoadOnce();
		if (a_index >= g_mine.size() || a_name.empty()) {
			return false;
		}
		const auto old = g_mine[a_index].name;
		g_mine[a_index].name = a_name;
		if (!SaveFile(a_message)) {
			g_mine[a_index].name = old;
			return false;
		}
		a_message = "Renamed to \"" + a_name + "\".";
		return true;
	}

	bool Move(std::size_t a_index, int a_by, std::string& a_message)
	{
		LoadOnce();
		const auto to = static_cast<std::ptrdiff_t>(a_index) + a_by;
		if (a_index >= g_mine.size() || to < 0 || to >= static_cast<std::ptrdiff_t>(g_mine.size())) {
			return false;
		}
		std::swap(g_mine[a_index], g_mine[static_cast<std::size_t>(to)]);
		if (!SaveFile(a_message)) {
			std::swap(g_mine[a_index], g_mine[static_cast<std::size_t>(to)]);
			return false;
		}
		a_message.clear();
		return true;
	}

	bool Replace(std::size_t a_index, const Swatch& a_swatch, std::string& a_message)
	{
		LoadOnce();
		if (a_index >= g_mine.size()) {
			return false;
		}
		const auto old = g_mine[a_index];
		g_mine[a_index] = a_swatch;
		if (!SaveFile(a_message)) {
			g_mine[a_index] = old;
			return false;
		}
		a_message = "Updated \"" + a_swatch.name + "\".";
		return true;
	}

	void Preview(const Swatch& a_swatch, float a_out[3])
	{
		for (int c = 0; c < 3; ++c) {
			a_out[c] = a_swatch.hasRgb ? a_swatch.rgb[c] : std::clamp(kBase[c] * a_swatch.tone * a_swatch.color[c], 0.0f, 1.0f);
		}
	}
}
