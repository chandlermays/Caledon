/*------------------------------
| File: EngineVersion.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <string_view>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| EngineVersion
	| ------------------------------------
	| Role:
	|	Defines the engine's version identifier used to distinguish engine releases.
	|
	| Responsibility:
	|	Provides a compile-time version string that is embedded into project files, allowing the engine
	|	to identify the version under which a project was created and detect projects originating from
	|	a newer engine version.
	---------------------------------------------------------------------------------------------------*/
	inline constexpr std::string_view kEngineVersion = "2.0.0";
}