/*------------------------------
| File: EngineVersion.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <string_view>

namespace CaledonEngine
{
	// Written into every project file, so a project made by a newer engine can be noticed when an older one opens it
	inline constexpr std::string_view kEngineVersion = "2.0.0";
}