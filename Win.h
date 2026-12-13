#pragma once

// small Windows helpers, kept out of the game code so <Windows.h> macros never reach it
namespace FMST::Win
{
	bool ModuleLoaded(const wchar_t* a_name);
}
