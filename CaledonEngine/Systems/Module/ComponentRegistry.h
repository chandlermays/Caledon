/*------------------------------
| File: ComponentRegistry.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "../Engine/ISubsystem.h"
#include "../Reflection/ComponentTypeDescriptor.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace CaledonEngine
{
	class Component;

	/*---------------------------------------------------------------------------------------
	| --- ComponentRegistry: Maps Component type names to their descriptors: how to     --- |
	| ---                    create them and which properties they have. This lets      --- |
	| ---                    the engine build Components it doesn't know at compile     --- |
	| ---                    time (e.g. the game module's) from a name, and gives the   --- |
	| ---                    Editor and scene files the property lists. The engine's    --- |
	| ---                    own types are registered in Initialize (BuiltInComponents) --- |
	---------------------------------------------------------------------------------------*/
	class ComponentRegistry : public ISubsystem
	{
	public:
		using CreateFunction = CreateComponentFunction;										// Function that creates a new Component of one type

	private:
		std::unordered_map<std::string, ComponentTypeDescriptor> m_descriptors;				// The descriptor of each registered Component name

	public:
		static constexpr std::string_view kName = "ComponentRegistry";						// Unique name used for registration and lookup

		ComponentRegistry() = default;														// Constructor
		~ComponentRegistry() override = default;											// Destructor
		ComponentRegistry(const ComponentRegistry&) = delete;								// Prevent copy-construction
		ComponentRegistry& operator=(const ComponentRegistry&) = delete;					// Prevent copy-assignment
		ComponentRegistry(ComponentRegistry&&) = delete;									// Prevent move-construction
		ComponentRegistry& operator=(ComponentRegistry&&) = delete;							// Prevent move-assignment

		std::string_view Name() const noexcept override;									// Returns the Subsystem's name
		bool Initialize(EngineContext& context) override;									// Registers the engine's built-in Component types
		void Shutdown() noexcept override;													// Forgets every registered Component

		bool Register(ComponentTypeDescriptor descriptor);									// Registers a Component type from its descriptor; false if the name is empty or taken
		bool Register(std::string_view name, CreateFunction create);						// Registers a Component type with no described properties; false if the name is taken
		bool Unregister(std::string_view name) noexcept;									// Removes a Component type; false if it wasn't registered
		bool IsRegistered(std::string_view name) const;										// Returns whether a Component type is registered
		std::unique_ptr<Component> Create(std::string_view name) const;						// Creates a Component by name, or nullptr if unknown or not addable (Transform)

		const ComponentTypeDescriptor* GetDescriptor(std::string_view name) const;			// Returns the descriptor of a Component type, or nullptr if unknown
		std::vector<const ComponentTypeDescriptor*> GetDescriptors() const;				// Returns every descriptor, sorted by category then name (for the Add Component menu)
	};
}
