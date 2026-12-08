/*------------------------------
| File: SceneViewQueries.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneViewQueries.h"

#include "CaledonEngine/Systems/Rendering/Camera/CameraView2D.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <algorithm>
#include <cmath>

namespace
{
	using namespace CaledonEngine;

	/*--------------------------------------------------------------------
	| --- ForEachGameObject: Visits a GameObject and its descendants --- |
	--------------------------------------------------------------------*/
	template<typename Visitor>
	void ForEachGameObject(const GameObject& gameObject, Visitor& visit)
	{
		visit(gameObject);
		for (const auto& pChild : gameObject.GetChildren())
		{
			if (pChild)
				ForEachGameObject(*pChild, visit);
		}
	}

	/*--------------------------------------------------------------
	| --- ForEachInScene: Visits every GameObject in the Scene --- |
	--------------------------------------------------------------*/
	template<typename Visitor>
	void ForEachInScene(const Scene& scene, Visitor visit)
	{
		for (const auto& pObject : scene.GetGameObjects())
		{
			if (pObject)
				ForEachGameObject(*pObject, visit);
		}
	}
}

/*-------------------------------------
| --- Public Function Definitions --- |
-------------------------------------*/
/*-------------------------------------------------------------------------------------
| --- IsShown: Returns whether a GameObject is active and not pending destruction --- |
-------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneViewQueries::IsShown(const CaledonEngine::GameObject& gameObject)
{
	return gameObject.IsActiveInHierarchy() && !gameObject.IsPendingDestroy();
}

/*----------------------------------------------------------
| --- IsDrawnSprite: Returns whether a sprite is drawn --- |
----------------------------------------------------------*/
bool CaledonEditor::SceneViewQueries::IsDrawnSprite(const CaledonEngine::SpriteComponent& sprite)
{
	return sprite.IsActive() && !sprite.IsPendingDestroy() && sprite.GetSprite() != nullptr;
}

/*-------------------------------------------------------------------------
| --- HasDrawnSprite: Returns whether a GameObject has a drawn sprite --- |
-------------------------------------------------------------------------*/
bool CaledonEditor::SceneViewQueries::HasDrawnSprite(const CaledonEngine::GameObject& gameObject)
{
	for (const CaledonEngine::SpriteComponent* pSprite : gameObject.GetComponents<CaledonEngine::SpriteComponent>())
	{
		if (IsDrawnSprite(*pSprite))
			return true;
	}
	return false;
}

/*--------------------------------------------------------------------------------------
| --- HasUsableScale: Returns whether a GameObject's scale is nonzero on both axes --- |
--------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneViewQueries::HasUsableScale(const CaledonEngine::GameObject& gameObject)
{
	const CaledonEngine::Vector2f& scale = gameObject.GetTransform().GetScale();
	return scale.x != 0.0f && scale.y != 0.0f;
}

/*-----------------------------------------------------------------------
| --- SpriteWorldCorners: Returns a sprite's corners in world space --- |
-----------------------------------------------------------------------*/
std::array<CaledonEngine::Vector2f, 4> CaledonEditor::SceneViewQueries::SpriteWorldCorners(const CaledonEngine::SpriteComponent& sprite)
{
	using CaledonEngine::Vector2f;
	const CaledonEngine::RectFloat bounds = sprite.GetLocalBounds();
	const CaledonEngine::Transform& transform = sprite.GetOwner()->GetTransform();
	return {
		transform.TransformPoint(Vector2f{ bounds.Left(), bounds.m_y }),
		transform.TransformPoint(Vector2f{ bounds.Right(), bounds.m_y }),
		transform.TransformPoint(Vector2f{ bounds.Right(), bounds.m_y + bounds.m_height }),
		transform.TransformPoint(Vector2f{ bounds.Left(), bounds.m_y + bounds.m_height }) };
}

/*--------------------------------------------------------------------------------------
| --- ContainsLocalPoint: Returns whether a local point is inside a sprite's shape --- |
--------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneViewQueries::ContainsLocalPoint(const CaledonEngine::SpriteComponent& sprite, const CaledonEngine::Vector2f& localPoint)
{
	const CaledonEngine::RectFloat bounds = sprite.GetLocalBounds();
	if (bounds.m_width <= 0.0f || bounds.m_height <= 0.0f)
		return false;

	if (sprite.GetShapeType() == CaledonEngine::ShapeType::kCircle)
	{
		const float dx = (localPoint.x - (bounds.m_x + bounds.m_width * 0.5f)) / (bounds.m_width * 0.5f);
		const float dy = (localPoint.y - (bounds.m_y + bounds.m_height * 0.5f)) / (bounds.m_height * 0.5f);
		return dx * dx + dy * dy <= 1.0f;
	}

	return localPoint.x >= bounds.m_x && localPoint.x <= bounds.m_x + bounds.m_width
		&& localPoint.y >= bounds.m_y && localPoint.y <= bounds.m_y + bounds.m_height;
}

/*-------------------------------------------------------------------------
| --- DistanceToSegment: Returns a point's distance to a line segment --- |
-------------------------------------------------------------------------*/
float CaledonEditor::SceneViewQueries::DistanceToSegment(const CaledonEngine::Vector2f& point, const CaledonEngine::Vector2f& a, const CaledonEngine::Vector2f& b)
{
	using CaledonEngine::Vector2f;
	const Vector2f ab = b - a;
	const float lengthSquared = ab.SqrMagnitude();
	const float t = (lengthSquared > 0.0f) ? std::clamp(Vector2f::Dot(point - a, ab) / lengthSquared, 0.0f, 1.0f) : 0.0f;
	return Vector2f::Distance(point, a + ab * t);
}

/*------------------------------------------------------------------
| --- ScreenBox: Returns the min and max corners of two points --- |
------------------------------------------------------------------*/
std::array<CaledonEngine::Vector2f, 2> CaledonEditor::SceneViewQueries::ScreenBox(const CaledonEngine::Vector2f& a, const CaledonEngine::Vector2f& b)
{
	using CaledonEngine::Vector2f;
	return { Vector2f{ std::min(a.x, b.x), std::min(a.y, b.y) }, Vector2f{ std::max(a.x, b.x), std::max(a.y, b.y) } };
}

/*---------------------------------------------------------------------------------------------------
| --- Pick: Returns the top-most GameObject at a screen point, or 0. Icons (GameObjects with no --- |
| ---       drawn sprite) are drawn over the sprites, so they are tested first, last drawn      --- |
| ---       first; then the sprites in reverse draw order                                       --- |
---------------------------------------------------------------------------------------------------*/
std::uint64_t CaledonEditor::SceneViewQueries::Pick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view, const CaledonEngine::Vector2f& screenPoint, bool includeIcons)
{
	using namespace CaledonEngine;

	if (includeIcons)
	{
		std::vector<const GameObject*> iconObjects;
		ForEachInScene(scene, [&iconObjects](const GameObject& gameObject)
			{
				if (IsShown(gameObject) && !HasDrawnSprite(gameObject))
					iconObjects.push_back(&gameObject);
			});

		for (auto it = iconObjects.rbegin(); it != iconObjects.rend(); ++it)
		{
			const Vector2f center = view.WorldToScreenPoint((*it)->GetTransform().GetPosition());
			if (Vector2f::Distance(center, screenPoint) <= kIconRadius + kIconPickSlack)
				return (*it)->GetID();
		}
	}

	const Vector2f worldPoint = view.ScreenToWorldPoint(screenPoint);
	std::vector<const SpriteComponent*> sprites;
	RenderingSubsystem::GatherSprites(scene, sprites);
	for (auto it = sprites.rbegin(); it != sprites.rend(); ++it)
	{
		const SpriteComponent& sprite = **it;
		const GameObject* pOwner = sprite.GetOwner();
		if (!pOwner || !HasUsableScale(*pOwner))
			continue;

		if (ContainsLocalPoint(sprite, pOwner->GetTransform().InverseTransformPoint(worldPoint)))
			return pOwner->GetID();
	}

	return 0;
}

/*-----------------------------------------------------------------------------------------------
| --- FindInBox: Returns the GameObjects whose sprite's screen bounds or icon touch the box --- |
| ---            spanned by two screen points, sprites in draw order and then icons         --- |
-----------------------------------------------------------------------------------------------*/
std::vector<std::uint64_t> CaledonEditor::SceneViewQueries::FindInBox(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view,
	const CaledonEngine::Vector2f& cornerA, const CaledonEngine::Vector2f& cornerB, bool includeIcons)
{
	using namespace CaledonEngine;

	const std::array<Vector2f, 2> box = ScreenBox(cornerA, cornerB);
	std::vector<std::uint64_t> found;
	const auto add = [&found](std::uint64_t id)
		{
			if (std::find(found.begin(), found.end(), id) == found.end())
				found.push_back(id);
		};

	std::vector<const SpriteComponent*> sprites;
	RenderingSubsystem::GatherSprites(scene, sprites);
	for (const SpriteComponent* pSprite : sprites)
	{
		const GameObject* pOwner = pSprite->GetOwner();
		if (!pOwner || !HasUsableScale(*pOwner))
			continue;

		Vector2f spriteMin{ 0.0f, 0.0f };
		Vector2f spriteMax{ 0.0f, 0.0f };
		bool isFirst = true;
		for (const Vector2f& corner : SpriteWorldCorners(*pSprite))
		{
			const Vector2f point = view.WorldToScreenPoint(corner);
			spriteMin = isFirst ? point : Vector2f{ std::min(spriteMin.x, point.x), std::min(spriteMin.y, point.y) };
			spriteMax = isFirst ? point : Vector2f{ std::max(spriteMax.x, point.x), std::max(spriteMax.y, point.y) };
			isFirst = false;
		}

		if (spriteMax.x >= box[0].x && spriteMin.x <= box[1].x && spriteMax.y >= box[0].y && spriteMin.y <= box[1].y)
			add(pOwner->GetID());
	}

	if (includeIcons)
	{
		ForEachInScene(scene, [&](const GameObject& gameObject)
			{
				if (!IsShown(gameObject) || HasDrawnSprite(gameObject))
					return;

				const Vector2f center = view.WorldToScreenPoint(gameObject.GetTransform().GetPosition());
				if (center.x + kIconRadius >= box[0].x && center.x - kIconRadius <= box[1].x && center.y + kIconRadius >= box[0].y && center.y - kIconRadius <= box[1].y)
					add(gameObject.GetID());
			});
	}

	return found;
}

/*----------------------------------------------------------------------------------------------------
| --- ConstrainMove: Returns a drag's world delta locked to the handle's axis. With a snap size, --- |
| ---                the moved point (startWorld + delta) is rounded to the nearest multiple on  --- |
| ---                each axis it moves along, so the gizmo lands on the grid                    --- |
----------------------------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEditor::SceneViewQueries::ConstrainMove(const CaledonEngine::Vector2f& startWorld, CaledonEngine::Vector2f delta, MoveAxis axis, float snapSize)
{
	if (axis == MoveAxis::X)	delta.y = 0.0f;
	if (axis == MoveAxis::Y)	delta.x = 0.0f;

	if (snapSize > 0.0f)
	{
		CaledonEngine::Vector2f target = startWorld + delta;
		if (axis != MoveAxis::Y)	target.x = std::round(target.x / snapSize) * snapSize;
		if (axis != MoveAxis::X)	target.y = std::round(target.y / snapSize) * snapSize;
		delta = target - startWorld;
	}

	return delta;
}

/*---------------------------------------------------------------------------------------------------
| --- SelectionBounds: Gets the world bounds of the objects' positions and the corners of their --- |
| ---                  drawn sprites (hidden or zero-scale objects add only their position);    --- |
| ---                  false if there are no objects                                            --- |
---------------------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneViewQueries::SelectionBounds(const std::vector<CaledonEngine::GameObject*>& objects, CaledonEngine::Vector2f& outMin, CaledonEngine::Vector2f& outMax)
{
	using namespace CaledonEngine;

	bool hasPoint = false;
	const auto include = [&](const Vector2f& point)
		{
			outMin = hasPoint ? Vector2f{ std::min(outMin.x, point.x), std::min(outMin.y, point.y) } : point;
			outMax = hasPoint ? Vector2f{ std::max(outMax.x, point.x), std::max(outMax.y, point.y) } : point;
			hasPoint = true;
		};

	for (const GameObject* pObject : objects)
	{
		if (!pObject)
			continue;

		include(pObject->GetTransform().GetPosition());
		if (!IsShown(*pObject) || !HasUsableScale(*pObject))
			continue;

		for (const SpriteComponent* pSprite : pObject->GetComponents<SpriteComponent>())
		{
			if (!IsDrawnSprite(*pSprite))
				continue;

			for (const Vector2f& corner : SpriteWorldCorners(*pSprite))
			{
				include(corner);
			}
		}
	}

	return hasPoint;
}
