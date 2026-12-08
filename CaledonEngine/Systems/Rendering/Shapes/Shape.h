/*------------------------------
| File: Shape.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Color.h"
#include "Utilities/Geometry/Rect.h"

namespace CaledonEngine
{
	class Renderer;

	/*--------------------------------------------------------------------------------------------------
	| ShapeType
	| ------------------------------------
	| Role:
	|	Identifies the geometric primitive represented by a Shape.
	|
	| Responsibility:
	|	Defines the supported shape types used to distinguish square, circle, triangle, and capsule
	|	geometry.
	--------------------------------------------------------------------------------------------------*/
	enum class ShapeType
	{
		kSquare,
		kCircle,
		kTriangle,
		kCapsule
	};

	/*--------------------------------------------------------------------------------------------------
	| Shape
	| ------------------------------------
	| Role:
	|	Defines an abstract base class for drawable geometric shapes.
	|
	| Responsibility:
	|	Stores the shape's type, dimensions, bounds, color, and fill state. Provides shared
	|	configuration and accessors for derived shapes, along with an interface for rendering them
	|	with a destination rectangle, color, rotation, and mirroring (from a negative scale). Includes a utility for rotating points
	|	around an origin.
	--------------------------------------------------------------------------------------------------*/
	class Shape
	{
	protected:
		ShapeType m_shapeType;																					// The type of the shape
		RectInt m_bounds;																						// The bounding rectangle of the shape
		Color m_color;																							// The color of the shape
		int m_width;																							// The width of the shape
		int m_height;																							// The height of the shape
		bool m_isFilled;																						// Whether the shape is filled or just an outline

		static Vector2f RotateAround(const Vector2f& point, const Vector2f& origin, float rotation);			// Rotates a point around an origin by the given angle (degrees)

	public:
		Shape(ShapeType type, const Color& color = Color::White(),
			int width = 100, int height = 100, bool isFilled = true);											// Constructor

		virtual ~Shape() = default;																				// Destructor
		Shape(const Shape&) = delete;																			// Prevent copy-construction
		Shape& operator=(const Shape&) = delete;																// Prevent copy-assignment
		Shape(Shape&&) = delete;																				// Prevent move-construction
		Shape& operator=(Shape&&) = delete;																		// Prevent move-assignment

		virtual void Render(Renderer* pRenderer, const RectFloat& destRect, const Color& color,					// Draws the shape onto the screen, mirrored inside destRect by the flips (negative scale), then
			float rotation, const Vector2f& origin, bool flipHorizontal, bool flipVertical) const = 0;			// rotated (degrees, clockwise on screen) around the origin

		void SetColor(const Color& color);																		// Sets the color of the shape
		void SetColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);				// Sets the color of the shape
		void SetWidth(int width);																				// Sets the width of the shape
		void SetHeight(int height);																				// Sets the height of the shape
		void SetSize(int width, int height);																	// Sets the size of the shape
		void SetFilled(bool isFilled);																			// Sets whether the shape is filled or just an outline

		ShapeType GetShapeType() const;																			// Returns the type of the shape
		RectInt GetBounds() const;																				// Returns the bounding rectangle of the shape
		const Color& GetColor() const;																			// Returns the color of the shape
		int GetWidth() const;																					// Returns the width of the shape
		int GetHeight() const;																					// Returns the height of the shape
		bool IsFilled() const;																					// Returns whether the shape is filled or just an outline
	};
}