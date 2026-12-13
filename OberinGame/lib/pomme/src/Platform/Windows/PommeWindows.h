#pragma once

#include "CompilerSupport/filesystem.h"

namespace Pomme::Platform::Windows
{
	fs::path GetPreferencesFolder();

	void SysBeep();
}
