/*------------------------------
| File: MissingComponent.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Scene/Component.h"

#include <string>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| GameObject
	| ------------------------------------
	| Role:
	|	Represents an object within a Scene hierarchy and serves as the container for Components.
	|
	| Responsibility:
	|	Maintains its identity, name, tag, physics layer, active state, and pending destruction state.
	|	Manages parent-child relationships, sibling ordering, and ownership of child GameObjects and
	|	attached Components. Provides lifecycle management, deferred destruction, Transform access,
	|	and templated methods for retrieving Components from itself and its hierarchy.
	--------------------------------------------------------------------------------------------------*/
	class MissingComponent final : public Component
	{
	private:
		std::string m_originalTypeName;																// The type the scene file asked for
		std::string m_serializedData;																// The component's JSON entry, exactly as it was in the file

	public:
		MissingComponent(std::string originalTypeName, std::string serializedData);					// Constructor
		~MissingComponent() override = default;														// Destructor

		const std::string& GetTypeName() const override;											// Returns "MissingComponent"
		const std::string& GetOriginalTypeName() const noexcept;									// Returns the type the scene file asked for
		const std::string& GetSerializedData() const noexcept;										// Returns the component's JSON entry from the file
	};
}