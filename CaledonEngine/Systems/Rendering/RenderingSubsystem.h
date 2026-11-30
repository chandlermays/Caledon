/*------------------------------
| File: RenderingSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Engine/ISubsystem.h"
#include "Systems/Engine/IRenderable.h"
#include "Systems/Rendering/Color.h"

#include <memory>
#include <string_view>
#include <vector>

namespace CaledonEngine
{
	class Camera2D;
	class CameraView2D;
	class EngineContext;
	class GameObject;
	class Renderer;
	class Scene;
	class SceneSubsystem;
	class SpriteComponent;
	class Texture;

	/*--------------------------------------------------------------------------------------------
	| --- CameraRenderResult: What RenderMainCamera found: the camera it drew through        --- |
	| ---                     (nullptr = none, so only black was drawn) and how many cameras --- |
	| ---                     wanted to be the main one                                      --- |
	--------------------------------------------------------------------------------------------*/
	struct CameraRenderResult
	{
		const Camera2D* pCamera = nullptr;																		// The main camera (nullptr if the scene has none)
		int mainCameraCount = 0;																				// How many active cameras have IsMain set (more than 1 is a mistake)
	};

	/*---------------------------------------------------------------------------------
	| --- RenderingSubsystem: Draws a Scene through the platform renderer. Each   --- |
	| ---                     draw gathers every active sprite (skipping inactive --- |
	| ---                     GameObjects and any waiting to be destroyed, with   --- |
	| ---                     their children), sorts them by layer and draws them --- |
	| ---                     in one pass through a view. Sprites with the same   --- |
	| ---                     layer keep their Scene order                        --- |
	| ---                                                                         --- |
	| ---                     Every frame, Render draws the current Scene through --- |
	| ---                     its main Camera2D, letterboxed to the reference     --- |
	| ---                     resolution's aspect, into the window (or the render --- |
	| ---                     target, when one is set). The Editor turns that off --- |
	| ---                     and draws its Scene and Game views itself           --- |
	---------------------------------------------------------------------------------*/
	class RenderingSubsystem final : public ISubsystem, public IRenderable
	{
	private:
		enum class CameraWarning { None, NoCamera, SeveralCameras };											// The camera problem last logged, so it is logged once rather than every frame

		std::unique_ptr<Renderer> m_pRendererAPI;								// The Platform Backend Renderer
		EngineContext* m_pContext;												// Non-owning pointer to the EngineContext, set in Initialize
		SceneSubsystem* m_pScenes;												// Non-owning pointer to the SceneSubsystem, looked up on first Render
		Texture* m_pRenderTarget;												// Non-owning pointer to the Texture to draw into (nullptr = the window)
		std::vector<const SpriteComponent*> m_drawList;							// The sprites to draw this frame, sorted by layer
		int m_referenceWidth;													// The reference resolution's width (the game's aspect is width / height)
		int m_referenceHeight;													// The reference resolution's height
		bool m_isDrawingCurrentScene;											// Whether Render draws the current Scene each frame (false in the Editor)
		CameraWarning m_lastCameraWarning;										// The camera problem last logged
		const Scene* m_pWarnedScene;											// The Scene that warning was about (a new Scene can warn again)

		static void CacheSprites(const GameObject& gameObject, std::vector<const SpriteComponent*>& outSprites);	// Adds a GameObject's drawable sprites (and its children's) to a list
		void DrawSprites(const Scene& scene, const CameraView2D& view);											// Draws the Scene's sprites through a view (nothing else)
		void RenderSprite(const SpriteComponent& sprite, const CameraView2D& view);								// Draws one sprite at its owner's world position, rotation and scale
		void ReportCameraProblems(const Scene& scene, const CameraRenderResult& result);						// Logs a missing camera, or more than one main camera, once per Scene

	public:
		static constexpr std::string_view kName = "Rendering";					// Unique name used for registration and lookup
		static constexpr int kDefaultReferenceWidth = 1920;						// The reference resolution when the project gives none
		static constexpr int kDefaultReferenceHeight = 1080;						// (1920x1080, 16:9)

		RenderingSubsystem();													// Constructor
		~RenderingSubsystem() override;											// Destructor

		std::string_view Name() const noexcept override;						// Returns the Subsystem's name
		bool Initialize(EngineContext& context) override;						// Starts the platform renderer on the open window
		void Shutdown() noexcept override;										// Shuts down the platform renderer

		void BeginFrame() override;												// Begins the renderer's frame
		void Render() override;													// Draws the current Scene through its main camera (unless turned off)
		void EndFrame() override;												// Presents the frame

		void RenderView(const Scene& scene, const CameraView2D& view,
			const Color& background, Texture* pTarget);							// Clears a target (nullptr = the window) to a color and draws the Scene through a view
		CameraRenderResult RenderMainCamera(const Scene& scene, Texture* pTarget);	// Clears a target to black and draws the Scene through its main camera, letterboxed to the reference aspect

		static void GatherSprites(const Scene& scene, std::vector<const SpriteComponent*>& outSprites);		// Lists the Scene's drawable sprites in draw order (layer, then Scene order)

		void SetReferenceResolution(int width, int height);						// Sets the reference resolution (values below 1 become 1)
		int GetReferenceWidth() const noexcept;									// Returns the reference resolution's width
		int GetReferenceHeight() const noexcept;								// Returns the reference resolution's height
		float GetReferenceAspect() const noexcept;								// Returns the game's aspect (width / height)

		bool IsDrawingCurrentScene() const noexcept;							// Checks if Render draws the current Scene each frame
		void SetDrawingCurrentScene(bool isDrawing);							// Turns Render's drawing of the current Scene on or off (the Editor turns it off)

		Texture* GetRenderTarget() const noexcept;								// Returns the Texture Render draws into, or nullptr for the window
		void SetRenderTarget(Texture* pTarget);									// Sets the Texture Render draws into (nullptr = the window)

		Renderer* GetRenderer() const noexcept;									// Returns the platform renderer
	};
}
