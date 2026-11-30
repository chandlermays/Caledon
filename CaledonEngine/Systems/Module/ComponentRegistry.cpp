/*------------------------------
| File: ComponentRegistry.cpp
| Author: Chandler Mays
------------------------------*/
#include "ComponentRegistry.h"

#include "Systems/Reflection/BuiltInComponents.h"
#include "Systems/Scene/Component.h"

#include <algorithm>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEngine::ComponentRegistry::Name() const noexcept
{
	return kName;
}

/*---------------------------------------------------------------------
| --- Initialize: Registers the engine's built-in Component types --- |
---------------------------------------------------------------------*/
bool CaledonEngine::ComponentRegistry::Initialize([[maybe_unused]] EngineContext& context)
{
	RegisterBuiltInComponents(*this);
	return true;
}

/*------------------------------------------------------
| --- Shutdown: Forgets every registered Component --- |
------------------------------------------------------*/
void CaledonEngine::ComponentRegistry::Shutdown() noexcept
{
	m_descriptors.clear();
}

/*-------------------------------------------------------------------------------------------------------
| --- Register: Registers a Component type from its descriptor; false if the name is empty or taken --- |
-------------------------------------------------------------------------------------------------------*/
bool CaledonEngine::ComponentRegistry::Register(ComponentTypeDescriptor descriptor)
{
	if (descriptor.name.empty())
		return false;

	std::string name = descriptor.name;
	return m_descriptors.emplace(std::move(name), std::move(descriptor)).second;
}

/*---------------------------------------------------------------------------
| --- Register: Registers a Component type with no described properties --- |
---------------------------------------------------------------------------*/
bool CaledonEngine::ComponentRegistry::Register(std::string_view name, CreateFunction create)
{
	if (name.empty() || !create)
		return false;

	ComponentTypeDescriptor descriptor;
	descriptor.name = std::string{ name };
	descriptor.create = create;
	return Register(std::move(descriptor));
}

/*----------------------------------------------
| --- Unregister: Removes a Component type --- |
----------------------------------------------*/
bool CaledonEngine::ComponentRegistry::Unregister(std::string_view name) noexcept
{
	return m_descriptors.erase(std::string{ name }) > 0;
}

/*----------------------------------------------------------------------
| --- IsRegistered: Returns whether a Component type is registered --- |
----------------------------------------------------------------------*/
bool CaledonEngine::ComponentRegistry::IsRegistered(std::string_view name) const
{
	return m_descriptors.find(std::string{ name }) != m_descriptors.end();
}

/*----------------------------------------------------------------------------------------------------
| --- Create: Creates a Component by name, or nullptr if unknown or not addable (e.g. Transform) --- |
----------------------------------------------------------------------------------------------------*/
std::unique_ptr<CaledonEngine::Component> CaledonEngine::ComponentRegistry::Create(std::string_view name) const
{
	auto it = m_descriptors.find(std::string{ name });
	if (it == m_descriptors.end() || !it->second.create)
		return nullptr;

	return std::unique_ptr<CaledonEngine::Component>{ it->second.create() };
}

/*------------------------------------------------------------------------------------------
| --- GetDescriptor: Returns the descriptor of a Component type, or nullptr if unknown --- |
------------------------------------------------------------------------------------------*/
const CaledonEngine::ComponentTypeDescriptor* CaledonEngine::ComponentRegistry::GetDescriptor(std::string_view name) const
{
	auto it = m_descriptors.find(std::string{ name });
	return (it != m_descriptors.end()) ? &it->second : nullptr;
}

/*-------------------------------------------------------------------------------------------------------------
| --- GetDescriptors: Returns every descriptor, sorted by category then name (for the Add Component menu) --- |
-------------------------------------------------------------------------------------------------------------*/
std::vector<const CaledonEngine::ComponentTypeDescriptor*> CaledonEngine::ComponentRegistry::GetDescriptors() const
{
	std::vector<const ComponentTypeDescriptor*> descriptors;
	descriptors.reserve(m_descriptors.size());

	for (const auto& [name, descriptor] : m_descriptors)
	{
		descriptors.push_back(&descriptor);
	}

	std::sort(descriptors.begin(), descriptors.end(), [](const ComponentTypeDescriptor* a, const ComponentTypeDescriptor* b)
		{
			return (a->category != b->category) ? a->category < b->category : a->name < b->name;
		});

	return descriptors;
}