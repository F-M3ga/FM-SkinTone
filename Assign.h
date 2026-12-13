#pragma once

// Preset assignments: "this character always uses that preset", in every save.
// Stored in Data\SKSE\Plugins\FMPostRacemenu\Assignments.json (with MO2: in overwrite).
// A character is stored as "player" or "Plugin.esp|0x00ABCD", so it works with any load order.
namespace FMST::Assign
{
	struct Entry
	{
		std::string key;     // "player" or "Plugin.esp|0x00ABCD"
		std::string name;    // shown in the menu
		std::string preset;  // preset name
		RE::FormID id{ 0 };  // resolved in this game, 0 when the plugin is not loaded
	};

	// game thread
	std::string KeyOf(const RE::TESForm* a_form);  // empty when the form cannot be stored (made in game)
	void Load();                                   // at kDataLoaded: read the file and resolve the characters

	// the player character can also be stored as "player:Name": that one wins over plain "player",
	// so each character you play can have its own look
	std::string PlayerKey(const std::string& a_playerName);
	void SetPlayerName(const std::string& a_name);  // game thread, after loading or picking the player
	std::string PlayerName();

	// any thread
	std::optional<std::string> PresetFor(RE::FormID a_refId, RE::FormID a_baseId);
	std::vector<Entry> List();
	bool Set(const std::string& a_key, const std::string& a_name, const std::string& a_preset, RE::FormID a_id, std::string& a_message);
	bool Remove(const std::string& a_key, std::string& a_message);
	bool RenamePreset(const std::string& a_from, const std::string& a_to);
}
