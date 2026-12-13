#pragma once

#include <filesystem>

// Safe writing of the mod's own files (presets, palette, assignments).
// A file is written to "name.tmp" first and then swapped in one step, and the previous version is
// kept as "name.bak". A crash or full disk while saving never leaves a half-written file, and a
// broken file is read from its backup.
namespace FMST::SafeFile
{
	bool Write(const std::filesystem::path& a_file, const std::string& a_text, std::string& a_error);

	// the file's text, or its backup's when the file is missing or a_valid rejects it
	std::optional<std::string> Read(const std::filesystem::path& a_file, const std::function<bool(const std::string&)>& a_valid = {});

	// removes the file and its backup
	bool Remove(const std::filesystem::path& a_file);
}
