#include "Assign.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>

namespace FMST::Assign
{
	namespace
	{
		namespace fs = std::filesystem;
		using json = nlohmann::json;

		std::mutex g_lock;
		std::vector<Entry> g_entries;

		fs::path File()
		{
			return fs::path("Data") / "SKSE" / "Plugins" / "FM-SkinTone" / "Assignments.json";
		}

		RE::FormID Resolve(const std::string& a_key)
		{
			if (a_key == "player") {
				return 0x14;
			}
			const auto bar = a_key.find('|');
			if (bar == std::string::npos) {
				return 0;
			}
			const auto plugin = a_key.substr(0, bar);
			RE::FormID local = 0;
			try {
				local = static_cast<RE::FormID>(std::stoul(a_key.substr(bar + 1), nullptr, 16));
			} catch (...) {
				return 0;
			}
			auto data = RE::TESDataHandler::GetSingleton();
			return data ? data->LookupFormID(local, plugin) : 0;
		}

		// call with g_lock held
		bool WriteFile(std::string& a_message)
		{
			json root;
			root["version"] = 1;
			root["assignments"] = json::array();
			for (auto& e : g_entries) {
				root["assignments"].push_back({ { "character", e.key }, { "name", e.name }, { "preset", e.preset } });
			}
			std::error_code ec;
			fs::create_directories(File().parent_path(), ec);
			const auto tmp = fs::path(File()).concat(".tmp");
			{
				std::ofstream out(tmp, std::ios::trunc);
				if (!out) {
					a_message = "Could not write Assignments.json.";
					return false;
				}
				out << root.dump(2) << '\n';
			}
			fs::rename(tmp, File(), ec);  // replace in one step, so a crash never leaves half a file
			if (ec) {
				a_message = "Could not write Assignments.json.";
				return false;
			}
			return true;
		}
	}

	std::string KeyOf(const RE::TESForm* a_form)
	{
		if (!a_form) {
			return {};
		}
		if (a_form->GetFormID() == 0x14) {
			return "player";
		}
		if (a_form->IsDynamicForm()) {
			return {};  // made in game (0xFF...), has no stable id
		}
		auto file = a_form->GetFile(0);
		if (!file) {
			return {};
		}
		return std::format("{}|0x{:06X}", file->GetFilename(), a_form->GetLocalFormID());
	}

	void Load()
	{
		std::vector<Entry> entries;
		std::ifstream in(File());
		if (in) {
			try {
				const auto root = json::parse(in);
				for (auto& item : root.value("assignments", json::array())) {
					Entry e;
					e.key = item.value("character", "");
					e.name = item.value("name", "");
					e.preset = item.value("preset", "");
					if (e.key.empty() || e.preset.empty()) {
						continue;
					}
					e.id = Resolve(e.key);
					if (e.id == 0) {
						logger::info("Assignment for {} ({}) skipped: plugin not loaded", e.name, e.key);
					}
					entries.push_back(std::move(e));
				}
			} catch (const std::exception& ex) {
				logger::error("Assignments.json could not be read: {}", ex.what());
			}
		}
		logger::info("{} preset assignment(s)", entries.size());
		std::lock_guard lock(g_lock);
		g_entries = std::move(entries);
	}

	std::optional<std::string> PresetFor(RE::FormID a_refId, RE::FormID a_baseId)
	{
		std::lock_guard lock(g_lock);
		// the character itself wins over its base (a base assignment covers every copy of an NPC)
		for (auto& e : g_entries) {
			if (e.id != 0 && e.id == a_refId) {
				return e.preset;
			}
		}
		for (auto& e : g_entries) {
			if (e.id != 0 && e.id == a_baseId) {
				return e.preset;
			}
		}
		return std::nullopt;
	}

	std::vector<Entry> List()
	{
		std::lock_guard lock(g_lock);
		return g_entries;
	}

	bool Set(const std::string& a_key, const std::string& a_name, const std::string& a_preset, RE::FormID a_id, std::string& a_message)
	{
		if (a_key.empty()) {
			a_message = "This character cannot be stored (made in game, no fixed id).";
			return false;
		}
		std::lock_guard lock(g_lock);
		auto it = std::ranges::find(g_entries, a_key, &Entry::key);
		if (it == g_entries.end()) {
			g_entries.push_back({ a_key, a_name, a_preset, a_id });
		} else {
			it->name = a_name;
			it->preset = a_preset;
			it->id = a_id;
		}
		if (!WriteFile(a_message)) {
			return false;
		}
		a_message = std::format("{} now always uses preset \"{}\".", a_name, a_preset);
		logger::info("{}", a_message);
		return true;
	}

	bool Remove(const std::string& a_key, std::string& a_message)
	{
		std::lock_guard lock(g_lock);
		auto it = std::ranges::find(g_entries, a_key, &Entry::key);
		if (it == g_entries.end()) {
			a_message = "No preset assigned.";
			return false;
		}
		const auto name = it->name;
		g_entries.erase(it);
		if (!WriteFile(a_message)) {
			return false;
		}
		a_message = name + " no longer has a preset.";
		return true;
	}

	bool RenamePreset(const std::string& a_from, const std::string& a_to)
	{
		std::lock_guard lock(g_lock);
		bool changed = false;
		for (auto& e : g_entries) {
			if (e.preset == a_from) {
				e.preset = a_to;
				changed = true;
			}
		}
		std::string msg;
		return !changed || WriteFile(msg);
	}
}
