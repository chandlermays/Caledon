/*------------------------------
| File: Square.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Shapes/Shape.h"

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Square
	| ------------------------------------
	| Role:
	|	Represents a drawable square-shaped geometric primitive.
	|
	| Responsibility:
	|	Extends Shape with square-specific initialization and rendering. Rotates the four corners of
	|	the destination rectangle around the supplied origin and uses the Renderer to draw the
	|	resulting quad with the configured fill state.
	--------------------------------------------------------------------------------------------------*/
	class Square : public Shape
	{
	public:
		Square(const Color& color = Color::White(), int size = 100, bool isFilled = true);					// Constructor
		~Square() override = default;																		// Destructor

		void Render(Renderer* pRenderer, const RectFloat& destRect, const Color& color,						// Draws the square onto the screen, rotated around the origin
			float rotation, const Vector2f& origin, bool flipHorizontal, bool flipVertical) const override;
	};
}