/*------------------------------
| File: SpriteComponent.cpp
| Author: Chandler Mays
------------------------------*/
#include "SpriteComponent.h"

#include "Systems/Rendering/Resources/Sprite.h"
#include "Systems/Rendering/Shapes/Capsule.h"
#include "Systems/Rendering/Shapes/Circle.h"
#include "Systems/Rendering/Shapes/Square.h"
#include "Systems/Rendering/Shapes/Triangle.h"

#include <algorithm>
#include <cmath>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the SpriteComponent with default values --- |
-------------------------------------------------------------------------*/
CaledonEngine::SpriteComponent::SpriteComponent()
	: Component()
	, m_pSprite{ nullptr }
	, m_color{ 255, 255, 255, 255 }
	, m_layer{ 0 }
	, m_texturePath{}
{
	RebuildShape(ShapeType::kSquare, 100, 100, Color::White());
}

/*-------------------------------------------------------
| --- Destructor: Cleans up any allocated resources --- |
-------------------------------------------------------*/
CaledonEngine::SpriteComponent::~SpriteComponent() = default;

/*---------------------------------------------------
| --- SetSprite: Sets the sprite to be rendered --- |
---------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetSprite(std::unique_ptr<Sprite> pSprite)
{
	m_pSprite = std::move(pSprite);
}

/*-------------------------------------------------
| --- SetColor: Sets the color of the sprite  --- |
-------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetColor(const Color& color)
{
	m_color = color;
}

/*-------------------------------------------------
| --- SetColor: Sets the color of the sprite  --- |
-------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	m_color.r = r;
	m_color.g = g;
	m_color.b = b;
	m_color.a = a;
}

/*------------------------------------------------------------
| --- SetLayer: Sets the draw order layer of the sprite  --- |
------------------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetLayer(int layer)
{
	m_layer = layer;
}

/*-------------------------------------------------------------
| --- GetTypeName: Returns the type name of the Component --- |
-------------------------------------------------------------*/
const std::string& CaledonEngine::SpriteComponent::GetTypeName() const
{
	static const std::string typeName = "SpriteComponent";
	return typeName;
}

/*----------------------------------------------------
| --- GetSprite: Returns a pointer to the sprite --- |
----------------------------------------------------*/
CaledonEngine::Sprite* CaledonEngine::SpriteComponent::GetSprite() const
{
	return m_pSprite.get();
}

/*---------------------------------------------------
| --- GetColor: Returns the color of the sprite --- |
---------------------------------------------------*/
const CaledonEngine::Color& CaledonEngine::SpriteComponent::GetColor() const
{
	return m_color;
}

/*--------------------------------------------------------------
| --- GetLayer: Returns the draw order layer of the sprite --- |
--------------------------------------------------------------*/
int CaledonEngine::SpriteComponent::GetLayer() const
{
	return m_layer;
}

/*------------------------------------------------------------------------------------------------
| --- GetShapeType: Returns the primitive shape drawn (Square when the sprite isn't a shape) --- |
------------------------------------------------------------------------------------------------*/
CaledonEngine::ShapeType CaledonEngine::SpriteComponent::GetShapeType() const
{
	const Shape* pShape = m_pSprite ? m_pSprite->GetShape() : nullptr;
	return pShape ? pShape->GetShapeType() : ShapeType::kSquare;
}

/*--------------------------------------------------------------------------------
| --- SetShapeType: Switches the primitive shape, keeping its size and color --- |
--------------------------------------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetShapeType(ShapeType type)
{
	const Vector2f size = GetSize();
	RebuildShape(type, static_cast<int>(size.x), static_cast<int>(size.y), GetShapeColor());
}

/*-----------------------------------------------------------
| --- GetSize: Returns the size of the shape, in pixels --- |
-----------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::SpriteComponent::GetSize() const
{
	const Shape* pShape = m_pSprite ? m_pSprite->GetShape() : nullptr;
	if (!pShape)
		return Vector2f{ 0.0f, 0.0f };

	return Vector2f{ static_cast<float>(pShape->GetWidth()), static_cast<float>(pShape->GetHeight()) };
}

/*---------------------------------------------------------------------------------------------------
| --- SetSize: Sets the size of the shape, in pixels (rounded, and at least 1x1). The sprite is --- |
| ---          rebuilt, because it works out its own size from the shape when it is created     --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetSize(const Vector2f& size)
{
	const int width = std::max(1, static_cast<int>(std::lround(size.x)));
	const int height = std::max(1, static_cast<int>(std::lround(size.y)));
	RebuildShape(GetShapeType(), width, height, GetShapeColor());
}

/*------------------------------------------------------------------------------
| --- GetShapeColor: Returns the color of the shape (the tint is GetColor) --- |
------------------------------------------------------------------------------*/
CaledonEngine::Color CaledonEngine::SpriteComponent::GetShapeColor() const
{
	const Shape* pShape = m_pSprite ? m_pSprite->GetShape() : nullptr;
	return pShape ? pShape->GetColor() : Color::White();
}

/*----------------------------------------------------
| --- SetShapeColor: Sets the color of the shape --- |
----------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetShapeColor(const Color& color)
{
	if (Shape* pShape = m_pSprite ? m_pSprite->GetShape() : nullptr)
	{
		pShape->SetColor(color);
	}
}

/*-----------------------------------------------------------------
| --- GetTexturePath: Returns the path of the texture to draw --- |
-----------------------------------------------------------------*/
const std::string& CaledonEngine::SpriteComponent::GetTexturePath() const noexcept
{
	return m_texturePath;
}

/*---------------------------------------------------------------------------------------------------
| --- SetTexturePath: Sets the path of the texture to draw. It is only stored (and saved with   --- |
| ---                 the scene) for now; loading textures comes with assets, a later milestone --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetTexturePath(const std::string& texturePath)
{
	m_texturePath = texturePath;
}

/*---------------------------------------------------------------------------------------
| --- GetPixelsPerUnit: Returns how many of the sprite's pixels make one world unit --- |
---------------------------------------------------------------------------------------*/
int CaledonEngine::SpriteComponent::GetPixelsPerUnit() const
{
	return m_pSprite ? m_pSprite->GetPixelsPerUnit() : 100;
}

/*-------------------------------------------------------------------------------------------------
| --- SetPixelsPerUnit: Sets how many of the sprite's pixels make one world unit (at least 1) --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEngine::SpriteComponent::SetPixelsPerUnit(int pixelsPerUnit)
{
	if (m_pSprite)
	{
		m_pSprite->SetPixelsPerUnit(std::max(1, pixelsPerUnit));
	}
}

/*--------------------------------------------------------------------------------------------------
| --- GetLocalBounds: Returns the sprite's rectangle in its GameObject's local space, in units --- |
| ---                 ({ left, bottom, width, height }, +y up). The pivot is the local origin: --- |
| ---                 (0, 0) puts it at the bottom-left corner, (0.5, 0.5) at the center       --- |
--------------------------------------------------------------------------------------------------*/
CaledonEngine::RectFloat CaledonEngine::SpriteComponent::GetLocalBounds() const
{
	if (!m_pSprite)
		return RectFloat{};

	const float pixelsPerUnit = static_cast<float>(std::max(1, m_pSprite->GetPixelsPerUnit()));
	const float width = static_cast<float>(m_pSprite->GetPixelWidth()) / pixelsPerUnit;
	const float height = static_cast<float>(m_pSprite->GetPixelHeight()) / pixelsPerUnit;
	const Vector2f& pivot = m_pSprite->GetPivot();

	return RectFloat{ -pivot.x * width, -pivot.y * height, width, height };
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*----------------------------------------------------------------------------------------------------
| --- RebuildShape: Replaces the sprite with a new primitive shape, keeping its pivot and pixels --- |
| ---               per unit (and whether the old shape was filled)                              --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEngine::SpriteComponent::RebuildShape(ShapeType type, int width, int height, const Color& color)
{
	width = std::max(1, width);
	height = std::max(1, height);

	const Shape* pOldShape = m_pSprite ? m_pSprite->GetShape() : nullptr;
	const bool isFilled = pOldShape ? pOldShape->IsFilled() : true;

	std::unique_ptr<Shape> pShape;
	switch (type)
	{
	case ShapeType::kCircle:	pShape = std::make_unique<Circle>(color, width / 2, isFilled);		break;
	case ShapeType::kTriangle:	pShape = std::make_unique<Triangle>(color, width, height, isFilled);	break;
	case ShapeType::kCapsule:	pShape = std::make_unique<Capsule>(color, width, height, isFilled);	break;
	case ShapeType::kSquare:
	default:					pShape = std::make_unique<Square>(color, width, isFilled);			break;
	}
	pShape->SetSize(width, height);															// Circle and Square take one size; this makes ovals and rectangles

	std::unique_ptr<Sprite> pSprite = Sprite::CreateFromShape(std::move(pShape), m_pSprite ? m_pSprite->GetPixelsPerUnit() : 100);
	if (m_pSprite)
	{
		pSprite->SetPivot(m_pSprite->GetPivot());
	}

	m_pSprite = std::move(pSprite);
}
