#pragma once

#include "SkinTone.h"

// Presets are small text files in Data\SKSE\Plugins\FMPostRacemenu\Presets (with MO2: in overwrite).
// They are not tied to a save or a character, so you can load one anywhere.
namespace FMST::Presets
{
	std::vector<std::string> List();
	bool Save(const std::string& a_name, const Values& a_values, std::string& a_message);
	bool Load(const std::string& a_name, Values& a_values, std::string& a_message);
	bool Remove(const std::string& a_name, std::string& a_message);
	std::string Folder();
}
