/*------------------------------
| File: ComponentRegistry.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Engine/ISubsystem.h"
#include "Systems/Reflection/ComponentTypeDescriptor.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace CaledonEngine
{
	class Component;

	/*---------------------------------------------------------------------------------------------------
	| ComponentRegistry
	| ------------------------------------
	| Role:
	|	Serves as the central registry for Component types recognized by the engine.
	|
	| Responsibility:
	|	Registers, unregisters, and looks up Component type descriptors, providing the engine with the
	|	means to create Components by name and access their reflected properties and metadata. Supports
	|	both built-in and game-module Component types for runtime creation, scene serialization, and Editor
	|	interaction.
	---------------------------------------------------------------------------------------------------*/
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
		std::vector<const ComponentTypeDescriptor*> GetDescriptors() const;					// Returns every descriptor, sorted by category then name (for the Add Component menu)
	};
}