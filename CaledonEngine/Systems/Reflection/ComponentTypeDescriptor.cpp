/*------------------------------
| File: ComponentTypeDescriptor.cpp
| Author: Chandler Mays
------------------------------*/
#include "ComponentTypeDescriptor.h"

#include "Systems/Assets/AssetPath.h"

#include <algorithm>
#include <cctype>

namespace
{
	/*---------------------------------------------------------------------------------------------
	| --- VariantIndexOf: Returns which PropertyValue alternative a PropertyType is stored as --- |
	---------------------------------------------------------------------------------------------*/
	std::size_t VariantIndexOf(CaledonEngine::PropertyType type)
	{
		using CaledonEngine::PropertyType;
		switch (type)
		{
		case PropertyType::Bool:		return 0;
		case PropertyType::Int:			return 1;
		case PropertyType::Enum:		return 1;
		case PropertyType::Float:		return 2;
		case PropertyType::Vector2:		return 3;
		case PropertyType::Color:		return 4;
		case PropertyType::String:		return 5;
		case PropertyType::AssetPath:	return 5;
		}
		return std::variant_npos;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------
| --- Get: Returns the property's value on the Component --- |
------------------------------------------------------------*/
CaledonEngine::PropertyValue CaledonEngine::PropertyDescriptor::Get(const Component& component) const
{
	if (!getter)
		return PropertyValue{};

	return getter(component);
}

/*---------------------------------------------------------------------------------------------------
| --- Set: Writes the value through the Component's setter. Refuses (returns false) a read-only --- |
| ---      property, a value of the wrong kind, an int that isn't one of an enum's options, or  --- |
| ---      an AssetPath outside the project. AssetPaths are normalized ('/', no "." parts) and  --- |
| ---      an empty one means "none"                                                            --- |
---------------------------------------------------------------------------------------------------*/
bool CaledonEngine::PropertyDescriptor::Set(Component& component, const PropertyValue& value) const
{
	if (IsReadOnly() || value.index() != VariantIndexOf(type))
		return false;

	if (type == PropertyType::Enum)
	{
		const int enumValue = std::get<int>(value);
		const auto& options = metadata.enumOptions;
		const bool isAllowed = std::any_of(options.begin(), options.end(), [enumValue](const EnumOption& option) { return option.value == enumValue; });
		if (!isAllowed)
			return false;
	}

	if (type == PropertyType::AssetPath)
	{
		const AssetPath path{ std::get<std::string>(value) };
		if (!path.IsEmpty() && !path.IsValid())
			return false;

		setter(component, PropertyValue{ path.GetString() });
		return true;
	}

	setter(component, value);
	return true;
}

/*-------------------------------------------------------------------
| --- IsReadOnly: Returns whether the property can't be written --- |
-------------------------------------------------------------------*/
bool CaledonEngine::PropertyDescriptor::IsReadOnly() const noexcept
{
	return metadata.isReadOnly || !setter;
}

/*---------------------------------------------------------------------------------------------------
| --- IsSaved: Returns whether scene files store the property (transient ones are runtime only) --- |
---------------------------------------------------------------------------------------------------*/
bool CaledonEngine::PropertyDescriptor::IsSaved() const noexcept
{
	return !metadata.isTransient;
}

/*--------------------------------------------------------------------------------------------------------------
| --- GetDisplayName: Returns the name with spaces between words ("FrictionCombine" -> "Friction Combine") --- |
--------------------------------------------------------------------------------------------------------------*/
std::string CaledonEngine::PropertyDescriptor::GetDisplayName() const
{
	std::string displayName;
	displayName.reserve(name.size() + 4);

	for (std::size_t i = 0; i < name.size(); ++i)
	{
		const unsigned char current = static_cast<unsigned char>(name[i]);
		if (i > 0 && std::isupper(current))
		{
			const unsigned char previous = static_cast<unsigned char>(name[i - 1]);
			const bool nextIsLower = (i + 1 < name.size()) && std::islower(static_cast<unsigned char>(name[i + 1]));

			// A new word starts at "aB" ("FrictionCombine") or at the last capital of an acronym followed by lowercase ("UIScale" -> "UI Scale")
			if (std::islower(previous) || std::isdigit(previous) || (std::isupper(previous) && nextIsLower))
			{
				displayName.push_back(' ');
			}
		}
		displayName.push_back(name[i]);
	}

	return displayName;
}

/*----------------------------------------------------------------------------------------------
| --- GetEnumName: Returns the name of an enum value, or "" if it isn't one of the options --- |
----------------------------------------------------------------------------------------------*/
std::string_view CaledonEngine::PropertyDescriptor::GetEnumName(int value) const
{
	for (const EnumOption& option : metadata.enumOptions)
	{
		if (option.value == value)
			return option.name;
	}
	return {};
}

/*--------------------------------------------------------------------------------------
| --- GetEnumValue: Returns the value of an enum name, if it is one of the options --- |
--------------------------------------------------------------------------------------*/
std::optional<int> CaledonEngine::PropertyDescriptor::GetEnumValue(std::string_view enumName) const
{
	for (const EnumOption& option : metadata.enumOptions)
	{
		if (option.name == enumName)
			return option.value;
	}
	return std::nullopt;
}

/*-----------------------------------------------------------------------
| --- FindProperty: Returns the property with that name, or nullptr --- |
-----------------------------------------------------------------------*/
const CaledonEngine::PropertyDescriptor* CaledonEngine::ComponentTypeDescriptor::FindProperty(std::string_view propertyName) const
{
	for (const PropertyDescriptor& property : properties)
	{
		if (property.name == propertyName)
			return &property;
	}
	return nullptr;
}

/*--------------------------------------------------------------------------
| --- CanBeAdded: Returns whether the Add Component menu can create it --- |
--------------------------------------------------------------------------*/
bool CaledonEngine::ComponentTypeDescriptor::CanBeAdded() const noexcept
{
	return create != nullptr;
}

/*----------------------------------------------------------------------------------------------------
| --- Asset: Makes a std::string property an AssetPath that accepts these extensions (with the   --- |
| ---        dot, e.g. ".png"; empty = any file). The Inspector shows it as a file field and the --- |
| ---        Project panel's renames and moves update it                                         --- |
----------------------------------------------------------------------------------------------------*/
CaledonEngine::PropertyBuilder& CaledonEngine::PropertyBuilder::Asset(std::vector<std::string> extensions)
{
	PropertyDescriptor& property = m_pDescriptor->properties[m_index];
	if (property.type == PropertyType::String)
	{
		property.type = PropertyType::AssetPath;
		property.metadata.assetExtensions = std::move(extensions);
	}
	return *this;
}