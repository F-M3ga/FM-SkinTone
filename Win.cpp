#include "Win.h"

#include <Windows.h>

namespace FMST::Win
{
	bool ModuleLoaded(const wchar_t* a_name)
	{
		return GetModuleHandleW(a_name) != nullptr;
	}
}
