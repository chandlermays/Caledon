/*------------------------------
| File: LayerMask.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <initializer_list>
#include <span>
#include <string>
#include <string_view>

namespace CaledonEngine
{
	class LayerRegistry;

	/*---------------------------------------------------------------------------------------------------
	| LayerMask
	| ------------------------------------
	| Role:
	|	Represents a bitmask of physics layers used to filter objects during collision detection and
	|	other layer-based queries.
	|
	| Responsibility:
	|	Stores the bitmask value identifying which layers are included, allowing individual layers
	|	to be selected or combined through bitwise mask operations. Provides utilities for converting
	|	between layer names and indices, constructing masks from layer names, and representing included
	|	layers as a string. Delegates layer name resolution and mask construction to LayerRegistry,
	|	allowing layer information to be accessed through an explicitly supplied registry rather than
	|	relying on globally accessible state.
	---------------------------------------------------------------------------------------------------*/
	struct LayerMask
	{
		int value = 0;																											// The bitmask value representing the layers included in this LayerMask

		constexpr LayerMask() noexcept = default;																				// Constructor

		constexpr LayerMask(int mask) noexcept																					// Parameterized Constructor
			: value{ mask }
		{ }

		constexpr operator int() const noexcept								{ return value; }									// Implicit conversion to an integer representing the bitmask value of the LayerMask

		std::string ToString(const LayerRegistry& registry) const;																// Lists the names of the included layers represented as a string

		static LayerMask GetMask(const LayerRegistry& registry, std::span<const std::string_view> layerNames);					// Returns a LayerMask that includes the layers specified by the given names
		static LayerMask GetMask(const LayerRegistry& registry, std::initializer_list<std::string_view> layerNames);			// Returns a LayerMask that includes the layers specified by the given names
		static std::string_view LayerToName(const LayerRegistry& registry, int layer);											// Returns the name of the layer corresponding to the given layer index
		static int NameToLayer(const LayerRegistry& registry, std::string_view layerName);										// Returns the index of the layer corresponding to the given layer name
	};
}