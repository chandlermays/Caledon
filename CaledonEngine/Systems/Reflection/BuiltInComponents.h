/*------------------------------
| File: BuiltInComponents.h
| Author: Chandler Mays
------------------------------*/
#pragma once

namespace CaledonEngine
{
	class ComponentRegistry;

	void RegisterBuiltInComponents(ComponentRegistry& registry);						// Registers the engine's own Component types and their properties
}
