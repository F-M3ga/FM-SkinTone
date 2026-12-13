#include "Presets.h"
#include "SafeFile.h"
#include "ValuesIO.h"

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
			return fs::path("Data") / "SKSE" / "Plugins" / "FMPostRacemenu" / "Presets";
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
		Values v = a_values;
		Sanitize(v);
		if (!SafeFile::Write(FileOf(name), ValuesIO::ToText(v), a_message)) {
			return false;
		}
		a_message = "Saved preset \"" + name + "\".";
		logger::info("{}", a_message);
		return true;
	}

	bool Load(const std::string& a_name, Values& a_values, std::string& a_message)
	{
		const auto text = SafeFile::Read(FileOf(Clean(a_name)), [](const std::string& a_text) {
			return a_text.find('=') != std::string::npos;  // an empty or cut-off file is not a preset
		});
		if (!text) {
			a_message = "Preset not found.";
			return false;
		}
		a_values = ValuesIO::FromText(*text);  // keys missing from an older preset keep their default
		a_message = "Loaded preset \"" + Clean(a_name) + "\".";
		return true;
	}

	bool Remove(const std::string& a_name, std::string& a_message)
	{
		if (!SafeFile::Remove(FileOf(Clean(a_name)))) {
			a_message = "Could not delete the preset.";
			return false;
		}
		a_message = "Deleted preset \"" + Clean(a_name) + "\".";
		return true;
	}
}
