/*------------------------------
| File: Ray2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Utilities/Math/Vector2.h"

#include <string>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Ray2D
	| ------------------------------------
	| Role:
	|	Represents a two-dimensional ray defined by an origin point and a direction vector.
	|
	| Responsibility:
	|	Stores the ray's origin and direction in world space. Provides a method for calculating points
	|	along the ray at a specified distance and a string representation for debugging and logging.
	|	Defaults to a ray originating at zero and pointing upward.
	--------------------------------------------------------------------------------------------------*/
	struct Ray2D
	{
		Vector2f m_origin;														// The starting point of the ray in world space
		Vector2f m_direction;													// The direction of the ray in world space

		Ray2D()																	// Constructor
			: m_origin(Vector2f::Zero())
			, m_direction(Vector2f::Up())
		{ }

		Ray2D(const Vector2f& origin, const Vector2f& direction)				// Parameterized Constructor
			: m_origin{ origin }
			, m_direction{ direction }
		{ }

		/*-----------------------------------------------------------------------------
		| --- GetPoint: Returns a point that lies at a given distance along a ray --- |
		-----------------------------------------------------------------------------*/
		constexpr Vector2f GetPoint(float distance) const noexcept
		{
			return m_origin + m_direction * distance;
		}

		/*-----------------------------------------------------------
		| --- ToString: Returns a formatted string for this ray --- |
		-----------------------------------------------------------*/
		std::string ToString() const
		{
			return "Ray2D(Origin: (" + std::to_string(m_origin.x) + ", " + std::to_string(m_origin.y) +
				"), Direction: (" + std::to_string(m_direction.x) + ", " + std::to_string(m_direction.y) + "))";
		}
	};
}