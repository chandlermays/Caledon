/*------------------------------
| File: MissingComponent.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Scene/Component.h"

#include <string>

namespace CaledonEngine
{
	/*-------------------------------------------------------------------------------------------------------
	| --- MissingComponent: Stands in for a Component whose type isn't registered when a scene loads    --- |
	| ---                   (e.g. the game module isn't loaded, or the type was renamed). It keeps the  --- |
	| ---                   component's entry from the scene file exactly as it was, and the            --- |
	| ---                   SceneSerializer writes it back unchanged, so saving the scene loses nothing --- |
	| ---                   (Unity's "missing script" does the same). It does nothing at runtime        --- |
	-------------------------------------------------------------------------------------------------------*/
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
