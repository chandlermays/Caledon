/*------------------------------
| File: RenderingSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "RenderingSubsystem.h"

#include "API/SDL/SDLRenderer.h"
#include "Renderer.h"
#include "Systems/Engine/EngineContext.h"
#include "Systems/Engine/LoggingSubsystem.h"
#include "Systems/Rendering/Camera/Camera2D.h"
#include "Systems/Rendering/Camera/CameraView2D.h"
#include "Systems/Rendering/Components/SpriteComponent.h"
#include "Systems/Rendering/Resources/Sprite.h"
#include "Systems/Rendering/Resources/Texture.h"
#include "Systems/Rendering/Shapes/Shape.h"
#include "Systems/Scene/GameObject.h"
#include "Systems/Scene/Scene.h"
#include "Systems/Scene/SceneSubsystem.h"
#include "Systems/Scene/Transform.h"
#include "Systems/Window/WindowSubsystem.h"

#include <algorithm>
#include <cmath>
#include <format>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*----------------------------------------------------------------------------
| --- Constructor: Constructs the RenderingSubsystem with default values --- |
----------------------------------------------------------------------------*/
CaledonEngine::RenderingSubsystem::RenderingSubsystem()
	: m_pRendererAPI{ nullptr }
	, m_pContext{ nullptr }
	, m_pScenes{ nullptr }
	, m_pRenderTarget{ nullptr }
	, m_drawList{}
	, m_referenceWidth{ kDefaultReferenceWidth }
	, m_referenceHeight{ kDefaultReferenceHeight }
	, m_isDrawingCurrentScene{ true }
	, m_lastCameraWarning{ CameraWarning::None }
	, m_pWarnedScene{ nullptr }
{
}

/*-----------------------------------------------------------------------------
| --- Destructor: Defined here so Renderer can stay a forward declaration --- |
-----------------------------------------------------------------------------*/
CaledonEngine::RenderingSubsystem::~RenderingSubsystem() = default;

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEngine::RenderingSubsystem::Name() const noexcept
{
	return kName;
}

/*---------------------------------------------------------------------
| --- Initialize: Starts the platform renderer on the open window --- |
---------------------------------------------------------------------*/
bool CaledonEngine::RenderingSubsystem::Initialize(EngineContext& context)
{
	WindowSubsystem* pWindowSubsystem = context.Get<WindowSubsystem>();
	if (!pWindowSubsystem || !pWindowSubsystem->GetWindow())
	{
		CE_LOG(context, LogLevel::Error, "Rendering", "No window is open. Register the WindowSubsystem before the RenderingSubsystem");
		return false;
	}

	// Only keep the renderer once it has fully started, so a failure leaves nothing behind.
	std::unique_ptr<Renderer> pRendererAPI = std::make_unique<SDLRenderer>();
	if (!pRendererAPI->Initialize(pWindowSubsystem->GetWindow()))
	{
		CE_LOG(context, LogLevel::Error, "Rendering", std::format("Renderer failed to start: {}", pRendererAPI->GetLastError()));
		return false;
	}

	m_pRendererAPI = std::move(pRendererAPI);
	m_pContext = &context;

	CE_LOG(context, LogLevel::Display, "Rendering", "Renderer started (SDL)");
	return true;
}

/*----------------------------------------------------
| --- Shutdown: Shuts down the platform renderer --- |
----------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::Shutdown() noexcept
{
	m_pContext = nullptr;
	m_pScenes = nullptr;
	m_pRenderTarget = nullptr;
	m_drawList.clear();
	m_lastCameraWarning = CameraWarning::None;
	m_pWarnedScene = nullptr;

	if (!m_pRendererAPI)
		return;

	m_pRendererAPI->Shutdown();
	m_pRendererAPI.reset();
}

/*-------------------------------------------------
| --- BeginFrame: Begins the renderer's frame --- |
-------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::BeginFrame()
{
	if (m_pRendererAPI)
	{
		m_pRendererAPI->BeginFrame();
	}
}

/*------------------------------------------------------------------------------------------------
| --- Render: Draws the current Scene through its main camera into the render target (or the --- |
| ---         window), unless the Editor has turned it off to draw its own views             --- |
------------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::Render()
{
	if (!m_pRendererAPI || !m_isDrawingCurrentScene)
		return;

	if (!m_pScenes && m_pContext)
	{
		m_pScenes = m_pContext->Get<SceneSubsystem>();
	}

	const Scene* pScene = m_pScenes ? m_pScenes->GetCurrentScene() : nullptr;
	if (!pScene || !pScene->IsActive())
		return;

	const CameraRenderResult result = RenderMainCamera(*pScene, m_pRenderTarget);
	ReportCameraProblems(*pScene, result);
}

/*--------------------------------------
| --- EndFrame: Presents the frame --- |
--------------------------------------*/
void CaledonEngine::RenderingSubsystem::EndFrame()
{
	if (m_pRendererAPI)
	{
		m_pRendererAPI->EndFrame();
	}
}

/*---------------------------------------------------------------------------------------------------
| --- RenderView: Clears a target (nullptr = the window) to a color and draws the Scene through --- |
| ---             a view, inside the view's viewport. The window is the target again afterwards --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::RenderView(const Scene& scene, const CameraView2D& view, const Color& background, Texture* pTarget)
{
	if (!m_pRendererAPI)
		return;

	m_pRendererAPI->SetRenderTarget(pTarget);
	m_pRendererAPI->Clear(background);
	DrawSprites(scene, view);
	m_pRendererAPI->SetRenderTarget(nullptr);
}

/*--------------------------------------------------------------------------------------------------
| --- RenderMainCamera: Clears a target (nullptr = the window) to black and draws the Scene    --- |
| ---                   through its main camera: the reference aspect is letterboxed into the  --- |
| ---                   target, filled with the camera's background color, and the camera's    --- |
| ---                   orthographic size fits its height. Without a main camera only black is --- |
| ---                   drawn. The player and the Editor's Game panel both draw this way       --- |
--------------------------------------------------------------------------------------------------*/
CaledonEngine::CameraRenderResult CaledonEngine::RenderingSubsystem::RenderMainCamera(const Scene& scene, Texture* pTarget)
{
	CameraRenderResult result;
	if (!m_pRendererAPI)
		return result;

	m_pRendererAPI->SetRenderTarget(pTarget);
	m_pRendererAPI->Clear(Color::Black());

	result.pCamera = Camera2D::FindMain(scene, &result.mainCameraCount);

	int width = 0;
	int height = 0;
	m_pRendererAPI->GetOutputSize(width, height);
	if (result.pCamera && width > 0 && height > 0)
	{
		// Whole pixels, so the bars and the view meet without a seam
		const RectFloat letterbox = CameraView2D::Letterbox(static_cast<float>(width), static_cast<float>(height), GetReferenceAspect());
		const RectInt pixels{
			static_cast<int>(std::lround(letterbox.m_x)), static_cast<int>(std::lround(letterbox.m_y)),
			std::max(1, static_cast<int>(std::lround(letterbox.m_width))), std::max(1, static_cast<int>(std::lround(letterbox.m_height))) };
		const RectFloat viewport{ static_cast<float>(pixels.m_x), static_cast<float>(pixels.m_y), static_cast<float>(pixels.m_width), static_cast<float>(pixels.m_height) };

		m_pRendererAPI->DrawRect(viewport, result.pCamera->GetBackgroundColor(), true);
		DrawSprites(scene, result.pCamera->MakeView(viewport));
	}

	m_pRendererAPI->SetRenderTarget(nullptr);
	return result;
}

/*---------------------------------------------------------------------------------------------------
| --- GatherSprites: Lists the Scene's drawable sprites in draw order: by layer (lowest first), --- |
| ---                then Scene order (a stable sort). The Editor picks in the reverse order    --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::GatherSprites(const Scene& scene, std::vector<const SpriteComponent*>& outSprites)
{
	outSprites.clear();
	for (const auto& pObject : scene.GetGameObjects())
	{
		if (pObject)
		{
			CacheSprites(*pObject, outSprites);
		}
	}

	std::stable_sort(outSprites.begin(), outSprites.end(),
		[](const SpriteComponent* a, const SpriteComponent* b) { return a->GetLayer() < b->GetLayer(); });		// The use of layer is loosely implemented; more of a placeholder than a concrete feature
}

/*-----------------------------------------------------------------------------------------
| --- SetReferenceResolution: Sets the reference resolution (values below 1 become 1) --- |
-----------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::SetReferenceResolution(int width, int height)
{
	m_referenceWidth = std::max(1, width);
	m_referenceHeight = std::max(1, height);
}

/*---------------------------------------------------------------------
| --- GetReferenceWidth: Returns the reference resolution's width --- |
---------------------------------------------------------------------*/
int CaledonEngine::RenderingSubsystem::GetReferenceWidth() const noexcept
{
	return m_referenceWidth;
}

/*-----------------------------------------------------------------------
| --- GetReferenceHeight: Returns the reference resolution's height --- |
-----------------------------------------------------------------------*/
int CaledonEngine::RenderingSubsystem::GetReferenceHeight() const noexcept
{
	return m_referenceHeight;
}

/*------------------------------------------------------------------------
| --- GetReferenceAspect: Returns the game's aspect (width / height) --- |
------------------------------------------------------------------------*/
float CaledonEngine::RenderingSubsystem::GetReferenceAspect() const noexcept
{
	return static_cast<float>(m_referenceWidth) / static_cast<float>(m_referenceHeight);
}

/*------------------------------------------------------------------------------------
| --- IsDrawingCurrentScene: Checks if Render draws the current Scene each frame --- |
------------------------------------------------------------------------------------*/
bool CaledonEngine::RenderingSubsystem::IsDrawingCurrentScene() const noexcept
{
	return m_isDrawingCurrentScene;
}

/*---------------------------------------------------------------------------------------------------
| --- SetDrawingCurrentScene: Turns Render's drawing of the current Scene on or off. The Editor --- |
| ---                         turns it off: its Scene and Game panels draw into their own       --- |
| ---                         Textures, and ImGui draws the window                              --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::SetDrawingCurrentScene(bool isDrawing)
{
	m_isDrawingCurrentScene = isDrawing;
}

/*-----------------------------------------------------------------------------------
| --- GetRenderTarget: Returns the Texture Render draws into (nullptr = window) --- |
-----------------------------------------------------------------------------------*/
CaledonEngine::Texture* CaledonEngine::RenderingSubsystem::GetRenderTarget() const noexcept
{
	return m_pRenderTarget;
}

/*--------------------------------------------------------------------------------
| --- SetRenderTarget: Sets the Texture Render draws into (nullptr = window) --- |
--------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::SetRenderTarget(Texture* pTarget)
{
	m_pRenderTarget = pTarget;
}

/*----------------------------------------------------
| --- GetRenderer: Returns the platform renderer --- |
----------------------------------------------------*/
CaledonEngine::Renderer* CaledonEngine::RenderingSubsystem::GetRenderer() const noexcept
{
	return m_pRendererAPI.get();
}



/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*-------------------------------------------------------------------------------------------
| --- CacheSprites: Adds a GameObject's drawable sprites (and its children's) to a list --- |
-------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::CacheSprites(const GameObject& gameObject, std::vector<const SpriteComponent*>& outSprites)
{
	// A GameObject waiting to be destroyed (and so its children) is no longer drawn
	if (!gameObject.IsActive() || gameObject.IsPendingDestroy())
		return;

	for (const auto& pComponent : gameObject.GetAllComponents())
	{
		const SpriteComponent* pSprite = dynamic_cast<const SpriteComponent*>(pComponent.get());
		if (pSprite && pSprite->IsActive() && !pSprite->IsPendingDestroy() && pSprite->GetSprite())
		{
			outSprites.push_back(pSprite);
		}
	}

	for (const auto& pChild : gameObject.GetChildren())
	{
		if (pChild)
			CacheSprites(*pChild, outSprites);
	}
}

/*-----------------------------------------------------------------------------------------------
| --- DrawSprites: Draws the Scene's sprites through a view, clipped to the view's viewport --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::DrawSprites(const Scene& scene, const CameraView2D& view)
{
	// Cache: one flat list of everything drawable, in draw order
	GatherSprites(scene, m_drawList);

	const RectFloat& viewport = view.GetViewport();
	const RectInt clip{
		static_cast<int>(std::floor(viewport.m_x)), static_cast<int>(std::floor(viewport.m_y)),
		static_cast<int>(std::ceil(viewport.m_width)), static_cast<int>(std::ceil(viewport.m_height)) };
	m_pRendererAPI->SetClipRect(&clip);

	// Draw: a single pass over the sorted list
	for (const SpriteComponent* pSprite : m_drawList)
	{
		RenderSprite(*pSprite, view);
	}

	m_pRendererAPI->SetClipRect(nullptr);
}

/*----------------------------------------------------------------------------------------------------
| --- RenderSprite: Draws one sprite with its owner's world pose through a view. Its size is its --- |
| ---               pixels / its pixels per unit x the world scale, in units; the view turns     --- |
| ---               that into screen pixels and flips y. World rotation is counter-clockwise, so --- |
| ---               it is negated for the screen. A negative scale mirrors the sprite around its --- |
| ---               pivot (textures flip; the shapes are symmetric, except a Triangle's -y)      --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::RenderSprite(const SpriteComponent& sprite, const CameraView2D& view)
{
	const GameObject* pOwner = sprite.GetOwner();
	Sprite* pSprite = sprite.GetSprite();
	if (!pOwner || !pSprite)
		return;

	const Transform& transform = pOwner->GetTransform();
	const Vector2f& scale = transform.GetScale();
	const RectFloat localBounds = sprite.GetLocalBounds();
	if (scale.x == 0.0f || scale.y == 0.0f || localBounds.m_width <= 0.0f || localBounds.m_height <= 0.0f)
		return;

	const bool flipHorizontal = scale.x < 0.0f;
	const bool flipVertical = scale.y < 0.0f;

	Vector2f pivot = pSprite->GetPivot();
	if (flipHorizontal)	pivot.x = 1.0f - pivot.x;
	if (flipVertical)	pivot.y = 1.0f - pivot.y;

	const float width = view.WorldToScreenSize(localBounds.m_width * std::abs(scale.x));
	const float height = view.WorldToScreenSize(localBounds.m_height * std::abs(scale.y));
	const Vector2f origin = view.WorldToScreenPoint(transform.GetPosition());

	// Skip sprites that can't reach the viewport at any rotation (the pivot can be anywhere in, or outside, the rectangle)
	const float reachX = width * std::max(std::abs(pivot.x), std::abs(1.0f - pivot.x));
	const float reachY = height * std::max(std::abs(pivot.y), std::abs(1.0f - pivot.y));
	const float reach = std::sqrt(reachX * reachX + reachY * reachY);
	const RectFloat& viewport = view.GetViewport();
	if (origin.x + reach < viewport.Left() || origin.x - reach > viewport.Right() || origin.y + reach < viewport.Top() || origin.y - reach > viewport.Bottom())
		return;

	// Screen space: the pivot's share of the width is to its left, and its share of the height is BELOW it (+y up in the world)
	const RectFloat destRect
	{
		origin.x - pivot.x * width,
		origin.y - (1.0f - pivot.y) * height,
		width,
		height
	};
	const float screenRotation = -transform.GetRotation();

	const Color& tint = sprite.GetColor();
	const bool isTinted = (tint != Color::White());

	if (pSprite->GetType() == SpriteType::kTexture)
	{
		Texture* pTexture = pSprite->GetTexture();
		if (!pTexture)
			return;

		const RectInt srcRect = pSprite->GetTextureRect();

		if (isTinted)
		{
			m_pRendererAPI->SetTextureColorMod(pTexture, tint.r, tint.g, tint.b);
			m_pRendererAPI->SetTextureAlphaMod(pTexture, tint.a);
		}

		m_pRendererAPI->RenderTextureRotated(pTexture, &srcRect, destRect, screenRotation, Vector2f{ origin.x - destRect.m_x, origin.y - destRect.m_y }, flipHorizontal, flipVertical);

		if (isTinted)
		{
			m_pRendererAPI->SetTextureColorMod(pTexture, 255, 255, 255);
			m_pRendererAPI->SetTextureAlphaMod(pTexture, 255);
		}
	}
	else if (pSprite->GetType() == SpriteType::kPrimitive)
	{
		Shape* pShape = pSprite->GetShape();
		if (!pShape)
			return;

		Color renderColor = pShape->GetColor();
		if (isTinted)
		{
			renderColor.r = static_cast<uint8_t>((renderColor.r * tint.r) / 255);
			renderColor.g = static_cast<uint8_t>((renderColor.g * tint.g) / 255);
			renderColor.b = static_cast<uint8_t>((renderColor.b * tint.b) / 255);
			renderColor.a = static_cast<uint8_t>((renderColor.a * tint.a) / 255);
		}

		pShape->Render(m_pRendererAPI.get(), destRect, renderColor, screenRotation, origin);		// Rotated around the transform's position (the pivot point)
	}
}

/*-------------------------------------------------------------------------------------------------
| --- ReportCameraProblems: Logs a Scene with no main camera, or with more than one, once per --- |
| ---                       Scene and problem (not every frame)                               --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEngine::RenderingSubsystem::ReportCameraProblems(const Scene& scene, const CameraRenderResult& result)
{
	CameraWarning warning = CameraWarning::None;
	if (!result.pCamera)
		warning = CameraWarning::NoCamera;
	else if (result.mainCameraCount > 1)
		warning = CameraWarning::SeveralCameras;

	if (warning == m_lastCameraWarning && &scene == m_pWarnedScene)
		return;

	m_lastCameraWarning = warning;
	m_pWarnedScene = &scene;
	if (!m_pContext)
		return;

	if (warning == CameraWarning::NoCamera)
	{
		CE_LOG(*m_pContext, LogLevel::Warning, "Rendering", "Scene '{}' has no main camera (an active Camera2D with IsMain set), so nothing is drawn", scene.GetName());
	}
	else if (warning == CameraWarning::SeveralCameras)
	{
		const GameObject* pOwner = result.pCamera->GetOwner();
		CE_LOG(*m_pContext, LogLevel::Warning, "Rendering", "Scene '{}' has {} main cameras; drawing through the first in the Hierarchy ('{}')",
			scene.GetName(), result.mainCameraCount, pOwner ? pOwner->GetName() : std::string{});
	}
}
