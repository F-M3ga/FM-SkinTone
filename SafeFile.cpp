#include "SafeFile.h"

#include <Windows.h>

#include <fstream>
#include <sstream>

namespace FMST::SafeFile
{
	namespace
	{
		namespace fs = std::filesystem;

		fs::path With(const fs::path& a_file, const char* a_ext)
		{
			return fs::path(a_file).concat(a_ext);
		}

		std::optional<std::string> Load(const fs::path& a_file)
		{
			std::ifstream in(a_file, std::ios::binary);
			if (!in) {
				return std::nullopt;
			}
			std::ostringstream ss;
			ss << in.rdbuf();
			return ss.str();
		}
	}

	bool Write(const fs::path& a_file, const std::string& a_text, std::string& a_error)
	{
		std::error_code ec;
		fs::create_directories(a_file.parent_path(), ec);
		const auto tmp = With(a_file, ".tmp");
		{
			std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
			if (!out) {
				a_error = "Could not write " + a_file.filename().string() + " (folder read-only?)";
				return false;
			}
			out << a_text;
			out.flush();
			if (!out) {
				a_error = "Could not write " + a_file.filename().string() + " (disk full?)";
				out.close();
				fs::remove(tmp, ec);
				return false;
			}
		}
		// the new file must read back exactly, or the old one stays
		if (Load(tmp) != a_text) {
			a_error = "Could not write " + a_file.filename().string() + " (it did not read back)";
			fs::remove(tmp, ec);
			return false;
		}
		if (fs::exists(a_file, ec)) {
			fs::copy_file(a_file, With(a_file, ".bak"), fs::copy_options::overwrite_existing, ec);
		}
		if (!MoveFileExW(tmp.c_str(), a_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
			a_error = "Could not replace " + a_file.filename().string();
			fs::remove(tmp, ec);
			return false;
		}
		return true;
	}

	std::optional<std::string> Read(const fs::path& a_file, const std::function<bool(const std::string&)>& a_valid)
	{
		for (const auto& path : { a_file, With(a_file, ".bak") }) {
			auto text = Load(path);
			if (!text) {
				continue;
			}
			if (a_valid && !a_valid(*text)) {
				logger::warn("{} is damaged, trying its backup", path.filename().string());
				continue;
			}
			if (path != a_file) {
				logger::warn("Using the backup {}", path.filename().string());
			}
			return text;
		}
		return std::nullopt;
	}

	bool Remove(const fs::path& a_file)
	{
		std::error_code ec;
		const bool ok = fs::remove(a_file, ec);
		fs::remove(With(a_file, ".bak"), ec);
		return ok;
	}
}
