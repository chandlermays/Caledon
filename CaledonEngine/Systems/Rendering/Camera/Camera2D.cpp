/*------------------------------
| File: Camera2D.cpp
| Author: Chandler Mays
------------------------------*/
#include "Camera2D.h"

#include "Systems/Scene/GameObject.h"
#include "Systems/Scene/Scene.h"
#include "Systems/Scene/Transform.h"

#include <algorithm>

namespace
{
	/*-----------------------------------------------------------------------------------------------
	| --- FindMainIn: Walks a GameObject and its children in hierarchy order, keeping the first --- |
	| ---             main camera and counting every one                                        --- |
	-----------------------------------------------------------------------------------------------*/
	void FindMainIn(const CaledonEngine::GameObject& gameObject, CaledonEngine::Camera2D*& pFirst, int& count)
	{
		// An inactive GameObject (or one being destroyed) switches off everything under it
		if (!gameObject.IsActive() || gameObject.IsPendingDestroy())
			return;

		for (CaledonEngine::Camera2D* pCamera : gameObject.GetComponents<CaledonEngine::Camera2D>())
		{
			if (pCamera->IsMain() && pCamera->IsActive() && !pCamera->IsPendingDestroy())
			{
				if (!pFirst)
					pFirst = pCamera;
				++count;
			}
		}

		for (const auto& pChild : gameObject.GetChildren())
		{
			if (pChild)
				FindMainIn(*pChild, pFirst, count);
		}
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------
| --- Constructor: Constructs the Camera2D with default values --- |
------------------------------------------------------------------*/
CaledonEngine::Camera2D::Camera2D()
	: Component()
	, m_orthographicSize{ kDefaultOrthographicSize }
	, m_backgroundColor{ kDefaultBackgroundColor }
	, m_isMain{ true }
{
}

/*-------------------------------------------------------------
| --- GetTypeName: Returns the type name of the Component --- |
-------------------------------------------------------------*/
const std::string& CaledonEngine::Camera2D::GetTypeName() const
{
	static const std::string typeName = "Camera2D";
	return typeName;
}

/*-----------------------------------------------------------------------------
| --- GetOrthographicSize: Returns half the view's height, in world units --- |
-----------------------------------------------------------------------------*/
float CaledonEngine::Camera2D::GetOrthographicSize() const noexcept
{
	return m_orthographicSize;
}

/*------------------------------------------------------------------------------------------
| --- SetOrthographicSize: Sets half the view's height (at least kMinOrthographicSize) --- |
------------------------------------------------------------------------------------------*/
void CaledonEngine::Camera2D::SetOrthographicSize(float orthographicSize)
{
	m_orthographicSize = std::max(orthographicSize, kMinOrthographicSize);
}

/*-----------------------------------------------------------------------
| --- GetBackgroundColor: Returns the color the view is filled with --- |
-----------------------------------------------------------------------*/
const CaledonEngine::Color& CaledonEngine::Camera2D::GetBackgroundColor() const noexcept
{
	return m_backgroundColor;
}

/*--------------------------------------------------------------------
| --- SetBackgroundColor: Sets the color the view is filled with --- |
--------------------------------------------------------------------*/
void CaledonEngine::Camera2D::SetBackgroundColor(const Color& color)
{
	m_backgroundColor = color;
}

/*-------------------------------------------------------------
| --- IsMain: Checks if it can be the scene's main camera --- |
-------------------------------------------------------------*/
bool CaledonEngine::Camera2D::IsMain() const noexcept
{
	return m_isMain;
}

/*-----------------------------------------------------------------
| --- SetMain: Sets whether it can be the scene's main camera --- |
-----------------------------------------------------------------*/
void CaledonEngine::Camera2D::SetMain(bool isMain)
{
	m_isMain = isMain;
}

/*----------------------------------------------------------------------------------
| --- GetPosition: Returns its GameObject's world position (the view's center) --- |
----------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::Camera2D::GetPosition() const
{
	return m_pOwner ? m_pOwner->GetTransform().GetPosition() : Vector2f{ 0.0f, 0.0f };
}

/*-----------------------------------------------------------------------------------------------
| --- GetViewSize: Returns the world size it shows for an aspect (width / height): 2 x size --- |
| ---              tall and aspect times that wide (Unity's orthographic bounds)            --- |
-----------------------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::Camera2D::GetViewSize(float aspect) const
{
	const float height = 2.0f * m_orthographicSize;
	return Vector2f{ height * std::max(aspect, 0.0f), height };
}

/*----------------------------------------------------------------------------------------------
| --- MakeView: Returns its view drawn into a viewport (the viewport's height fits 2 x the --- |
| ---           orthographic size; the rotation is ignored for now)                        --- |
----------------------------------------------------------------------------------------------*/
CaledonEngine::CameraView2D CaledonEngine::Camera2D::MakeView(const RectFloat& viewport) const
{
	return CameraView2D::Orthographic(GetPosition(), m_orthographicSize, viewport);
}

/*----------------------------------------------------------------------------------------------
| --- CanRender: Checks that it and its GameObject (with every parent) are active and that --- |
| ---            neither is waiting to be destroyed                                        --- |
----------------------------------------------------------------------------------------------*/
bool CaledonEngine::Camera2D::CanRender() const
{
	return IsActive() && !IsPendingDestroy() && m_pOwner && m_pOwner->IsActiveInHierarchy();
}

/*--------------------------------------------------------------------------------------------------
| --- FindMain: Returns the scene's main camera: the first active Camera2D with IsMain set, in --- |
| ---           hierarchy order (nullptr if none). pOutCount gets how many qualify, so the     --- |
| ---           caller can warn about more than one                                            --- |
--------------------------------------------------------------------------------------------------*/
CaledonEngine::Camera2D* CaledonEngine::Camera2D::FindMain(const Scene& scene, int* pOutCount)
{
	Camera2D* pFirst = nullptr;
	int count = 0;
	for (const auto& pObject : scene.GetGameObjects())
	{
		if (pObject)
			FindMainIn(*pObject, pFirst, count);
	}

	if (pOutCount)
		*pOutCount = count;
	return pFirst;
}

/*-----------------------------------------------------------------------------------------------
| --- CreateMainCameraObject: Makes a "Main Camera" GameObject (tag MainCamera) with a main --- |
| ---                         Camera2D, at the origin (New Scene adds one)                  --- |
-----------------------------------------------------------------------------------------------*/
std::unique_ptr<CaledonEngine::GameObject> CaledonEngine::Camera2D::CreateMainCameraObject()
{
	auto pGameObject = std::make_unique<GameObject>();
	pGameObject->SetName(kMainCameraName);
	pGameObject->SetTag(kMainCameraTag);
	pGameObject->AddComponent(std::make_unique<Camera2D>());
	return pGameObject;
}
