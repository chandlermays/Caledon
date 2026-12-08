/*------------------------------
| File: Circle.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Shapes/Shape.h"

namespace CaledonEngine
{
	class Renderer;

	/*--------------------------------------------------------------------------------------------------
	| Circle
	| ------------------------------------
	| Role:
	|	Represents a drawable circular geometric primitive.
	|
	| Responsibility:
	|	Extends Shape with circle-specific dimensions and rendering. Stores and exposes the circle's
	|	radius, keeps its width, height, and bounds synchronized when the radius changes, and renders
	|	the circle using the destination rectangle's center and scaled radius.
	--------------------------------------------------------------------------------------------------*/
	class Circle : public Shape
	{
	private:
		int m_radius;																						// The radius of the circle

	public:
		Circle(const Color& color = Color::White(), int radius = 50, bool isFilled = true);					// Constructor

		void Render(Renderer* pRenderer, const RectFloat& destRect, const Color& color,						// Draws the circle onto the screen, rotated around the origin
			float rotation, const Vector2f& origin, bool flipHorizontal, bool flipVertical) const override;

		void SetRadius(int radius);																			// Sets the radius of the circle
		int GetRadius() const;																				// Returns the radius of the circle
	};
}