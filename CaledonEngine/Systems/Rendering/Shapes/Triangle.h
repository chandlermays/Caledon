/*------------------------------
| File: Triangle.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Shapes/Shape.h"

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Triangle
	| ------------------------------------
	| Role:
	|	Represents a drawable triangular geometric primitive.
	|
	| Responsibility:
	|	Extends Shape with triangle-specific initialization and rendering. Calculates the three
	|	vertices from the destination rectangle, rotates them around the supplied origin, and uses
	|	the Renderer to draw the resulting triangle with the configured fill state.
	--------------------------------------------------------------------------------------------------*/
	class Triangle : public Shape
	{
	public:
		Triangle(const Color& color = Color::White(), int width = 100,								// Constructor
			int height = 100, bool isFilled = true);

		~Triangle() override = default;																// Destructor

		void Render(Renderer* pRenderer, const RectFloat& destRect, const Color& color,				// Draws the triangle onto the screen, rotated around the origin
			float rotation, const Vector2f& origin, bool flipHorizontal, bool flipVertical) const override;
	};
}