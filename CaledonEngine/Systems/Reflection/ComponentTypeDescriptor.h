/*------------------------------
| File: ComponentTypeDescriptor.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Color.h"
#include "Systems/Scene/Component.h"
#include "Utilities/Math/Vector2.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

/*-------------------------------------------------------------------------------------------------------
| Component type descriptors
| ------------------------------------
| Each Component type is described once: its name, how to create it, and a list of properties. The
| Editor's Inspector turns each property into a widget, and the scene serializer (Stage 5d) saves and
| loads the same list. Every property reads and writes through the Component's own Get/Set methods, so
| whatever a setter keeps in sync (mass -> inertia, radius -> collider shape) stays in sync.
|
| Transient properties (e.g. a RigidBody2D's current velocity) are shown but never saved.
|
| Property names are the keys scenes are saved with, so they are PascalCase without spaces
| ("FrictionCombine"); the Inspector shows them with spaces ("Friction Combine").
|
| Describing a type:
|     ComponentTypeBuilder<CircleCollider2D> builder{ descriptor };
|     builder.Category("Physics 2D");
|     builder.Property<float>("Radius", &CircleCollider2D::GetRadius, &CircleCollider2D::SetRadius).Min(0.0f);
|
| CaledonEngine never includes ImGui; the Editor maps each PropertyType to a widget.
-------------------------------------------------------------------------------------------------------*/
namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------
	| --- PropertyType: The kinds of value a property can hold (one widget each) --- |
	--------------------------------------------------------------------------------*/
	enum class PropertyType : std::uint8_t
	{
		Bool,
		Int,
		Float,
		Vector2,
		Color,
		String,
		Enum,												// Stored as an int; the names come from PropertyMetadata::enumOptions
		AssetPath											// Stored as a std::string: a project file ("Assets/Ball.png"); the allowed extensions come from PropertyMetadata::assetExtensions
	};

	using PropertyValue = std::variant<bool, int, float, Vector2f, Color, std::string>;		// Enum values use the int alternative, AssetPath values the std::string one

	/*---------------------------------------------------------
	| --- EnumOption: One named value of an Enum property --- |
	---------------------------------------------------------*/
	struct EnumOption
	{
		std::string name;									// The name shown in the Inspector and saved in scenes
		int value;											// The enum's underlying value
	};

	/*----------------------------------------------------------------------------------------------
	| --- PropertyMetadata: Optional hints for the Inspector. The setters still do their own   --- |
	| ---                   validation; these only shape the widget (e.g. a drag clamped at 0) --- |
	----------------------------------------------------------------------------------------------*/
	struct PropertyMetadata
	{
		std::optional<float> min;												// Smallest value the widget allows (Int, Float, Vector2)
		std::optional<float> max;												// Largest value the widget allows (Int, Float, Vector2)
		std::optional<float> step;												// How much one drag step changes the value
		bool isReadOnly = false;												// Shown but not editable (also set when there is no setter)
		bool isHidden = false;													// Saved in scenes but not shown in the Inspector
		bool isTransient = false;												// Shown in the Inspector but never saved in scenes (runtime information)
		std::string tooltip;													// Shown when hovering the property in the Inspector
		std::vector<EnumOption> enumOptions;									// The named values of an Enum property
		std::vector<std::string> assetExtensions;								// The file types an AssetPath property accepts (".png"); empty = any file
		std::function<bool(const Component&)> enabledWhen;						// When set, the Inspector greys the property out unless it returns true (e.g. Mass while Use Auto Mass is off)
	};

	/*--------------------------------------------------------------------------------------------
	| --- PropertyDescriptor: One property of a Component type, read and written through its --- |
	| ---                     Get/Set methods                                                --- |
	--------------------------------------------------------------------------------------------*/
	struct PropertyDescriptor
	{
		std::string name;																			// The key scenes are saved with (PascalCase, no spaces)
		PropertyType type = PropertyType::Float;													// The kind of value
		std::function<PropertyValue(const Component&)> getter;										// Reads the value from a Component
		std::function<void(Component&, const PropertyValue&)> setter;								// Writes the value into a Component (empty when read-only)
		PropertyMetadata metadata;																	// Optional hints for the Inspector

		PropertyValue Get(const Component& component) const;										// Returns the property's value on the Component
		bool Set(Component& component, const PropertyValue& value) const;							// Writes the value; false if read-only, the wrong kind, or not an allowed enum value
		bool IsReadOnly() const noexcept;															// Returns whether the property can't be written
		bool IsSaved() const noexcept;																// Returns whether scene files store the property (not transient)
		std::string GetDisplayName() const;															// Returns the name with spaces between words ("FrictionCombine" -> "Friction Combine")
		std::string_view GetEnumName(int value) const;												// Returns the name of an enum value, or "" if it isn't one of the options
		std::optional<int> GetEnumValue(std::string_view name) const;								// Returns the value of an enum name, if it is one of the options
	};

	using CreateComponentFunction = Component * (*)();												// Creates a new Component of a type (new'd; the caller takes ownership)

	/*---------------------------------------------------------------------------------------------------
	| --- ComponentTypeDescriptor: Everything the Editor and the scene files need to know about one --- |
	| ---                          Component type                                                   --- |
	---------------------------------------------------------------------------------------------------*/
	struct ComponentTypeDescriptor
	{
		std::string name;																			// Matches Component::GetTypeName()
		std::string category;																		// Groups the type in the Add Component menu (e.g. "Physics 2D")
		CreateComponentFunction create = nullptr;													// nullptr for types that can't be added (the Transform comes with every GameObject)
		bool allowMultiple = false;																	// Whether one GameObject may hold more than one
		std::vector<PropertyDescriptor> properties;													// The properties, in the order the Inspector shows them

		const PropertyDescriptor* FindProperty(std::string_view propertyName) const;				// Returns the property with that name, or nullptr
		bool CanBeAdded() const noexcept;															// Returns whether the Add Component menu can create it
	};

	namespace Reflection
	{
		/*-------------------------------------------------------------------------------------------------
		| --- PropertyTypeOf: Maps a C++ type to its PropertyType (bool, int, float, Vector2f, Color, --- |
		| ---                 std::string); anything else is a compile error                          --- |
		-------------------------------------------------------------------------------------------------*/
		template<typename T> struct PropertyTypeOf;
		template<> struct PropertyTypeOf<bool> { static constexpr PropertyType kValue = PropertyType::Bool; };
		template<> struct PropertyTypeOf<int> { static constexpr PropertyType kValue = PropertyType::Int; };
		template<> struct PropertyTypeOf<float> { static constexpr PropertyType kValue = PropertyType::Float; };
		template<> struct PropertyTypeOf<Vector2f> { static constexpr PropertyType kValue = PropertyType::Vector2; };
		template<> struct PropertyTypeOf<Color> { static constexpr PropertyType kValue = PropertyType::Color; };
		template<> struct PropertyTypeOf<std::string> { static constexpr PropertyType kValue = PropertyType::String; };
	}

	/*----------------------------------------------------------------------------------------
	| --- PropertyBuilder: Adds the optional metadata to a property just described, e.g. --- |
	| ---                  .Min(0.0f).Step(0.1f).Tooltip("...")                          --- |
	----------------------------------------------------------------------------------------*/
	class PropertyBuilder
	{
	private:
		ComponentTypeDescriptor* m_pDescriptor;										// The type being described (held by pointer: the property list can grow and move)
		std::size_t m_index;														// Which property this builder edits

		PropertyMetadata& Metadata() const { return m_pDescriptor->properties[m_index].metadata; }

	public:
		PropertyBuilder(ComponentTypeDescriptor& descriptor, std::size_t index) : m_pDescriptor{ &descriptor }, m_index{ index } {}

		PropertyBuilder& Min(float min) { Metadata().min = min; return *this; }												// Sets the smallest value the widget allows
		PropertyBuilder& Max(float max) { Metadata().max = max; return *this; }												// Sets the largest value the widget allows
		PropertyBuilder& Range(float min, float max) { Metadata().min = min; Metadata().max = max; return *this; }			// Sets both limits
		PropertyBuilder& Step(float step) { Metadata().step = step; return *this; }											// Sets how much one drag step changes the value
		PropertyBuilder& ReadOnly() { Metadata().isReadOnly = true; return *this; }											// Shows the value without letting it be edited
		PropertyBuilder& Hidden() { Metadata().isHidden = true; return *this; }												// Saves the value without showing it
		PropertyBuilder& Transient() { Metadata().isTransient = true; return *this; }										// Shows the value without saving it
		PropertyBuilder& Tooltip(std::string tooltip) { Metadata().tooltip = std::move(tooltip); return *this; }			// Sets the hover text
		PropertyBuilder& EnabledWhen(std::function<bool(const Component&)> predicate) { Metadata().enabledWhen = std::move(predicate); return *this; }	// Greys the property out in the Inspector unless the predicate holds
		PropertyBuilder& Asset(std::vector<std::string> extensions = {});													// Makes a std::string property an AssetPath that accepts these extensions (".png"; empty = any)
	};

	/*-----------------------------------------------------------------------------------------------------
	| --- ComponentTypeBuilder: Describes the properties of Component type C. Getters and setters are --- |
	| ---                       member-function pointers (of C or a base class such as Collider2D),   --- |
	| ---                       or lambdas taking (const C&) / (C&, value) where a method doesn't fit --- |
	-----------------------------------------------------------------------------------------------------*/
	template<typename C>
	class ComponentTypeBuilder
	{
		static_assert(std::is_base_of_v<Component, C>, "ComponentTypeBuilder: C must derive from Component");

	private:
		ComponentTypeDescriptor& m_descriptor;										// The descriptor being filled in

		PropertyBuilder AddProperty(PropertyDescriptor property)
		{
			if (!property.setter)
			{
				property.metadata.isReadOnly = true;
			}

			m_descriptor.properties.push_back(std::move(property));
			return PropertyBuilder{ m_descriptor, m_descriptor.properties.size() - 1 };
		}

	public:
		explicit ComponentTypeBuilder(ComponentTypeDescriptor& descriptor) : m_descriptor{ descriptor } {}

		/*-------------------------------------------------------------------------
		| --- Category: Sets where the type appears in the Add Component menu --- |
		-------------------------------------------------------------------------*/
		ComponentTypeBuilder& Category(std::string category)
		{
			m_descriptor.category = std::move(category);
			return *this;
		}

		/*----------------------------------------------------------------------------
		| --- AllowMultiple: Lets one GameObject hold more than one of this type --- |
		----------------------------------------------------------------------------*/
		ComponentTypeBuilder& AllowMultiple(bool allowMultiple = true)
		{
			m_descriptor.allowMultiple = allowMultiple;
			return *this;
		}

		/*------------------------------------------------------------------------------------------
		| --- Property: Describes a read/write property of type T (bool, int, float, Vector2f, --- |
		| ---           Color or std::string)                                                  --- |
		------------------------------------------------------------------------------------------*/
		template<typename T, typename Getter, typename Setter>
		PropertyBuilder Property(std::string name, Getter getter, Setter setter)
		{
			PropertyDescriptor property;
			property.name = std::move(name);
			property.type = Reflection::PropertyTypeOf<T>::kValue;
			property.getter = MakeGetter<T>(getter);
			property.setter = [setter](Component& component, const PropertyValue& value)
				{
					// dynamic_cast also guards against a descriptor being used on the wrong type of Component
					if (C* pTyped = dynamic_cast<C*>(&component))
					{
						std::invoke(setter, *pTyped, std::get<T>(value));
					}
				};
			return AddProperty(std::move(property));
		}

		/*------------------------------------------------------------
		| --- Property: Describes a read-only property of type T --- |
		------------------------------------------------------------*/
		template<typename T, typename Getter>
		PropertyBuilder Property(std::string name, Getter getter)
		{
			PropertyDescriptor property;
			property.name = std::move(name);
			property.type = Reflection::PropertyTypeOf<T>::kValue;
			property.getter = MakeGetter<T>(getter);
			return AddProperty(std::move(property));
		}

		/*----------------------------------------------------------------------------------------------
		| --- Enum: Describes an enum property. Only the listed values can be set, and their names --- |
		| ---       are what the Inspector shows and the scene files store                         --- |
		----------------------------------------------------------------------------------------------*/
		template<typename E, typename Getter, typename Setter>
		PropertyBuilder Enum(std::string name, Getter getter, Setter setter, std::vector<std::pair<std::string, E>> options)
		{
			static_assert(std::is_enum_v<E>, "ComponentTypeBuilder::Enum: E must be an enum");

			PropertyDescriptor property;
			property.name = std::move(name);
			property.type = PropertyType::Enum;
			for (auto& [optionName, optionValue] : options)
			{
				property.metadata.enumOptions.push_back(EnumOption{ std::move(optionName), static_cast<int>(optionValue) });
			}

			property.getter = [getter](const Component& component) -> PropertyValue
				{
					if (const C* pTyped = dynamic_cast<const C*>(&component))
						return static_cast<int>(std::invoke(getter, *pTyped));
					return 0;
				};
			property.setter = [setter](Component& component, const PropertyValue& value)
				{
					if (C* pTyped = dynamic_cast<C*>(&component))
					{
						std::invoke(setter, *pTyped, static_cast<E>(std::get<int>(value)));
					}
				};
			return AddProperty(std::move(property));
		}

	private:
		/*------------------------------------------------------------------------------
		| --- MakeGetter: Wraps a getter so it returns a PropertyValue holding a T --- |
		------------------------------------------------------------------------------*/
		template<typename T, typename Getter>
		static std::function<PropertyValue(const Component&)> MakeGetter(Getter getter)
		{
			return [getter](const Component& component) -> PropertyValue
				{
					if (const C* pTyped = dynamic_cast<const C*>(&component))
						return T(std::invoke(getter, *pTyped));
					return T{};
				};
		}
	};
}