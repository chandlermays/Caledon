/*------------------------------
| File: Capsule.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Shapes/Shape.h"

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Capsule
	| ------------------------------------
	| Role:
	|	Represents a drawable capsule-shaped geometric primitive.
	|
	| Responsibility:
	|	Extends Shape with capsule-specific rendering. Calculates the capsule's centerline and cap
	|	radius from the destination rectangle, rotates the endpoints around the supplied origin, and
	|	uses the Renderer to draw the capsule with the configured fill state.
	--------------------------------------------------------------------------------------------------*/
	class Capsule : public Shape
	{
	public:
		Capsule(const Color& color = Color::White(), int width = 100,							// Constructor
			int height = 200, bool isFilled = true);

		~Capsule() override = default;															// Destructor

		void Render(Renderer* pRenderer, const RectFloat& destRect, const Color& color,			// Draws the capsule onto the screen, rotated around the origin
			float rotation, const Vector2f& origin, bool flipHorizontal, bool flipVertical) const override;					
	};
}