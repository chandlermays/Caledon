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

	/*--------------------------------------------------------------------------------------------------
	| CameraRenderResult
	| ------------------------------------
	| Role:
	|	Describes the result of selecting the main camera for rendering a Scene.
	|
	| Responsibility:
	|	Stores a pointer to the camera selected for rendering and the number of active cameras
	|	designated as main. Allows the RenderingSubsystem to report missing or multiple main cameras
	|	and communicate which camera was used.
	--------------------------------------------------------------------------------------------------*/
	struct CameraRenderResult
	{
		const Camera2D* pCamera = nullptr;																				// The main camera (nullptr if the scene has none)
		int mainCameraCount = 0;																						// How many active cameras have IsMain set (more than 1 is a mistake)
	};

	/*--------------------------------------------------------------------------------------------------
	| RenderingSubsystem
	| ------------------------------------
	| Role:
	|	Manages Scene rendering through the platform-specific Renderer.
	|
	| Responsibility:
	|	Initializes and manages the renderer, controls frame rendering and render targets, and draws
	|	the current Scene through its main Camera2D. Gathers active SpriteComponents from the Scene
	|	hierarchy, sorts them by layer while preserving Scene order, and renders them through a
	|	CameraView2D. Also supports rendering arbitrary Scene views, configurable reference
	|	resolutions, and reporting missing or multiple main cameras. Can take a Renderer at
	|	construction instead of creating an SDL one, so tests run without a window.
	--------------------------------------------------------------------------------------------------*/
	class RenderingSubsystem final : public ISubsystem, public IRenderable
	{
	private:
		/*----------------------------------------------------------------------------------------------
		| CameraWarning
		| ------------------------------------
		| Role:
		|	Identifies camera configuration problems encountered during Scene rendering.
		|
		| Responsibility:
		|	Tracks whether a Scene has no main camera, multiple main cameras, or no camera-related
		|	problem. Allows the RenderingSubsystem to avoid repeatedly logging the same warning for
		|	the same Scene.
		----------------------------------------------------------------------------------------------*/
		enum class CameraWarning
		{
			None,
			NoCamera,
			SeveralCameras
		};

		std::unique_ptr<Renderer> m_pRendererAPI;																		// The platform-specific renderer backend
		EngineContext* m_pContext;																						// Non-owning pointer to the EngineContext
		SceneSubsystem* m_pScenes;																						// Non-owning pointer to the SceneSubsystem
		Texture* m_pRenderTarget;																						// Non-owning pointer to the target Texture
		std::vector<const SpriteComponent*> m_drawList;																	// Sprites to render this frame, sorted by layer
		int m_referenceWidth;																							// Reference resolution width
		int m_referenceHeight;																							// Reference resolution height
		bool m_isDrawingCurrentScene;																					// Whether Render outputs the current Scene each frame
		CameraWarning m_lastCameraWarning;																				// The last camera configuration problem reported
		const Scene* m_pWarnedScene;																					// The Scene associated with the last warning

		static void CacheSprites(const GameObject& gameObject, std::vector<const SpriteComponent*>& outSprites);		// Collects a GameObject's drawable sprites into a list
		void DrawSprites(const Scene& scene, const CameraView2D& view);													// Renders the Scene's sprites through a camera view
		void RenderSprite(const SpriteComponent& sprite, const CameraView2D& view);										// Renders a single sprite at its owner's transformed position
		void ReportCameraProblems(const Scene& scene, const CameraRenderResult& result);								// Logs camera issues once per Scene

	public:
		static constexpr std::string_view kName = "Rendering";															// Unique name used for registration and lookup
		static constexpr int kDefaultReferenceWidth = 1920;																// Default reference resolution width
		static constexpr int kDefaultReferenceHeight = 1080;															// Default reference resolution height

		RenderingSubsystem();																							// Constructor
		explicit RenderingSubsystem(std::unique_ptr<Renderer> pRenderer);												// Constructor that uses a given Renderer instead of starting SDL on the window (tests)
		~RenderingSubsystem() override;																					// Destructor

		std::string_view Name() const noexcept override;																// Returns the Subsystem's name
		bool Initialize(EngineContext& context) override;																// Starts the platform renderer on the open window (or the given Renderer, with no window needed)
		void Shutdown() noexcept override;																				// Shuts down the platform renderer

		void BeginFrame() override;																						// Begins a new render frame
		void Render() override;																							// Renders the current Scene through its main camera
		void EndFrame() override;																						// Presents the rendered frame to the display

		void RenderView(const Scene& scene, const CameraView2D& view,
			const Color& background, Texture* pTarget);																	// Renders a Scene through an arbitrary camera view

		CameraRenderResult RenderMainCamera(const Scene& scene, Texture* pTarget);										// Renders a Scene through its main camera with letterboxing

		static void GatherSprites(const Scene& scene, std::vector<const SpriteComponent*>& outSprites);					// Collects all drawable sprites from a Scene in draw order

		void SetReferenceResolution(int width, int height);																// Sets the reference aspect ratio and UI scale
		int GetReferenceWidth() const noexcept;																			// Returns the reference resolution width
		int GetReferenceHeight() const noexcept;																		// Returns the reference resolution height
		float GetReferenceAspect() const noexcept;																		// Returns the reference aspect ratio (width / height)

		bool IsDrawingCurrentScene() const noexcept;																	// Returns whether automatic Scene rendering is enabled
		void SetDrawingCurrentScene(bool isDrawing);																	// Enables or disables automatic Scene rendering

		Texture* GetRenderTarget() const noexcept;																		// Returns the target Texture, or nullptr for the window
		void SetRenderTarget(Texture* pTarget);																			// Sets the target Texture for rendering

		Renderer* GetRenderer() const noexcept;																			// Returns the platform renderer instance
	};
}