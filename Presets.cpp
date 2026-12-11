#include "Presets.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace FMST::Presets
{
	namespace
	{
		namespace fs = std::filesystem;

		fs::path Dir()
		{
			return fs::path("Data") / "SKSE" / "Plugins" / "FM-SkinTone" / "Presets";
		}

		// only letters, digits, space, - and _ ; no path tricks
		std::string Clean(const std::string& a_name)
		{
			std::string out;
			for (unsigned char c : a_name) {
				if (std::isalnum(c) || c == ' ' || c == '-' || c == '_') {
					out.push_back(static_cast<char>(c));
				}
			}
			while (!out.empty() && out.back() == ' ') {
				out.pop_back();
			}
			while (!out.empty() && out.front() == ' ') {
				out.erase(out.begin());
			}
			if (out.size() > 48) {
				out.resize(48);
			}
			return out;
		}

		fs::path FileOf(const std::string& a_name)
		{
			return Dir() / (a_name + ".ini");
		}

		struct Field
		{
			const char* key;
			float* f{ nullptr };
			bool* b{ nullptr };
			int* i{ nullptr };
			float lo{ 0.0f };
			float hi{ 0.0f };
		};

		std::vector<Field> Fields(Values& v)
		{
			return {
				{ "mode", nullptr, nullptr, &v.mode },
				{ "tone", &v.tone, nullptr, nullptr, 0.0f, 3.0f },
				{ "colorR", &v.color[0], nullptr, nullptr, 0.0f, 2.0f },
				{ "colorG", &v.color[1], nullptr, nullptr, 0.0f, 2.0f },
				{ "colorB", &v.color[2], nullptr, nullptr, 0.0f, 2.0f },
				{ "contrast", &v.contrast, nullptr, nullptr, 0.2f, 4.0f },
				{ "saturation", &v.saturation, nullptr, nullptr, 0.0f, 3.0f },
				{ "faceTone", &v.faceTone, nullptr, nullptr, 0.0f, 2.0f },
				{ "faceColorR", &v.faceColor[0], nullptr, nullptr, 0.0f, 2.0f },
				{ "faceColorG", &v.faceColor[1], nullptr, nullptr, 0.0f, 2.0f },
				{ "faceColorB", &v.faceColor[2], nullptr, nullptr, 0.0f, 2.0f },
				{ "faceFollows", nullptr, &v.faceFollows },
				{ "genitals", nullptr, &v.genitals },
				{ "autoMatch", nullptr, &v.autoMatch },
				{ "matchStrength", &v.matchStrength, nullptr, nullptr, 0.0f, 1.0f },
				{ "warmth", &v.warmth, nullptr, nullptr, 0.0f, 2.0f },
				{ "rim", &v.rim, nullptr, nullptr, 0.0f, 2.0f },
				{ "gloss", &v.gloss, nullptr, nullptr, 0.0f, 3.0f },
				{ "glossColorR", &v.glossColor[0], nullptr, nullptr, 0.0f, 2.0f },
				{ "glossColorG", &v.glossColor[1], nullptr, nullptr, 0.0f, 2.0f },
				{ "glossColorB", &v.glossColor[2], nullptr, nullptr, 0.0f, 2.0f },
				{ "opacity", &v.opacity, nullptr, nullptr, 0.0f, 1.0f },
				{ "shineSize", &v.shineSize, nullptr, nullptr, 0.1f, 4.0f },
				{ "recolorMakeup", nullptr, &v.recolorMakeup },
			};
		}
	}

	std::string Folder()
	{
		return Dir().string();
	}

	std::vector<std::string> List()
	{
		std::vector<std::string> out;
		std::error_code ec;
		if (!fs::is_directory(Dir(), ec)) {
			return out;
		}
		for (auto& e : fs::directory_iterator(Dir(), ec)) {
			if (e.is_regular_file(ec) && e.path().extension() == ".ini") {
				out.push_back(e.path().stem().string());
			}
		}
		std::ranges::sort(out);
		return out;
	}

	bool Save(const std::string& a_name, const Values& a_values, std::string& a_message)
	{
		const auto name = Clean(a_name);
		if (name.empty()) {
			a_message = "Type a name first (letters, digits, space, - or _).";
			return false;
		}
		std::error_code ec;
		fs::create_directories(Dir(), ec);
		std::ofstream file(FileOf(name), std::ios::trunc);
		if (!file) {
			a_message = "Could not write the preset file.";
			return false;
		}
		Values v = a_values;
		file << "; FM-SkinTone preset\n";
		for (auto& f : Fields(v)) {
			file << f.key << '=';
			if (f.f) {
				file << std::format("{:.3f}", *f.f);
			} else if (f.b) {
				file << (*f.b ? 1 : 0);
			} else if (f.i) {
				file << *f.i;
			}
			file << '\n';
		}
		a_message = "Saved preset \"" + name + "\".";
		logger::info("{}", a_message);
		return true;
	}

	bool Load(const std::string& a_name, Values& a_values, std::string& a_message)
	{
		std::ifstream file(FileOf(Clean(a_name)));
		if (!file) {
			a_message = "Preset not found.";
			return false;
		}
		Values v;  // keys missing from an older preset keep their default
		auto fields = Fields(v);
		std::string line;
		while (std::getline(file, line)) {
			const auto eq = line.find('=');
			if (line.empty() || line[0] == ';' || eq == std::string::npos) {
				continue;
			}
			const auto key = line.substr(0, eq);
			const auto value = line.substr(eq + 1);
			for (auto& f : fields) {
				if (key != f.key) {
					continue;
				}
				try {
					if (f.f) {
						const float x = std::stof(value);
						*f.f = std::isfinite(x) ? std::clamp(x, f.lo, f.hi) : *f.f;
					} else if (f.b) {
						*f.b = std::stoi(value) != 0;
					} else if (f.i) {
						*f.i = std::clamp(std::stoi(value), 0, 1);
					}
				} catch (...) {
				}
			}
		}
		a_values = v;
		a_message = "Loaded preset \"" + Clean(a_name) + "\".";
		return true;
	}

	bool Remove(const std::string& a_name, std::string& a_message)
	{
		std::error_code ec;
		if (!fs::remove(FileOf(Clean(a_name)), ec)) {
			a_message = "Could not delete the preset.";
			return false;
		}
		a_message = "Deleted preset \"" + Clean(a_name) + "\".";
		return true;
	}
}
