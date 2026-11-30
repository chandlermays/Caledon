/*------------------------------
| File: SpriteComponent.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Scene/Component.h"
#include "Systems/Rendering/Color.h"
#include "Systems/Rendering/Shapes/Shape.h"
#include "Utilities/Geometry/Rect.h"
#include "Utilities/Math/Vector2.h"

#include <cstdint>
#include <memory>
#include <string>

namespace CaledonEngine
{
	class Sprite;

	class SpriteComponent : public Component
	{
	private:
		std::unique_ptr<Sprite> m_pSprite;															// Pointer to the Sprite asset
		Color m_color;																				// Color of the sprite
		int m_layer;																				// Draw order layer of the sprite
		std::string m_texturePath;																	// Path of the texture to draw (stored and saved; loading textures comes with assets, a later milestone)

		void RebuildShape(ShapeType type, int width, int height, const Color& color);				// Replaces the sprite with a new primitive shape, keeping its pivot and pixels per unit

	public:
		SpriteComponent();																			// Constructor
		~SpriteComponent();																			// Destructor
		SpriteComponent(const SpriteComponent&) = delete;											// Prevent copy-construction
		SpriteComponent& operator=(const SpriteComponent&) = delete;								// Prevent copy-assignment
		SpriteComponent(SpriteComponent&&) = delete;												// Prevent move-construction
		SpriteComponent& operator=(SpriteComponent&&) = delete;										// Prevent move-assignment

		void SetSprite(std::unique_ptr<Sprite> pSprite);											// Sets the sprite to be rendered
		void SetColor(const Color& color);															// Sets the color of the sprite
		void SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a);									// Sets the color of the sprite
		void SetLayer(int layer);																	// Sets the draw order layer of the sprite

		const std::string& GetTypeName() const override;											// Returns the type name of the Component
		Sprite* GetSprite() const;																	// Returns a pointer to the sprite
		const Color& GetColor() const;																// Returns the color of the sprite
		int GetLayer() const;																		// Returns the draw order layer

		ShapeType GetShapeType() const;																// Returns the primitive shape drawn (Square when the sprite isn't a shape)
		void SetShapeType(ShapeType type);															// Switches the primitive shape, keeping its size and color
		Vector2f GetSize() const;																	// Returns the size of the shape, in pixels
		void SetSize(const Vector2f& size);															// Sets the size of the shape, in pixels (at least 1x1)
		Color GetShapeColor() const;																// Returns the color of the shape (the tint is GetColor)
		void SetShapeColor(const Color& color);														// Sets the color of the shape
		const std::string& GetTexturePath() const noexcept;											// Returns the path of the texture to draw
		void SetTexturePath(const std::string& texturePath);										// Sets the path of the texture to draw (not loaded yet)
		int GetPixelsPerUnit() const;																// Returns how many of the sprite's pixels make one world unit
		void SetPixelsPerUnit(int pixelsPerUnit);													// Sets how many of the sprite's pixels make one world unit (at least 1)
		RectFloat GetLocalBounds() const;														// Returns the sprite's rectangle in its GameObject's local space, in units ({ left, bottom, width, height }, +y up)
	};
}
