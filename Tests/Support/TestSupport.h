/*------------------------------
| File: TestSupport.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Systems/Engine/EngineManager.h"
#include "CaledonEngine/Systems/Rendering/Renderer.h"
#include "CaledonEngine/Systems/Rendering/Resources/Texture.h"
#include "CaledonEngine/Utilities/Math/Vector2.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace CaledonEngine
{
	class ComponentRegistry;
	class GameObject;
	class LoggingSubsystem;
	class Physics2DSubsystem;
	class Project;
	class RenderingSubsystem;
	class Scene;
	class SceneSubsystem;
}

namespace CaledonTests
{
	std::filesystem::path FixturePath(std::string_view relativePath);										// Returns a path inside Tests/Fixtures (the source folder, so fixtures are never stale copies)

	CaledonEngine::GameObject* MakeObject(CaledonEngine::Scene& scene, const std::string& name,
		const CaledonEngine::Vector2f& position = {}, CaledonEngine::GameObject* pParent = nullptr);		// Adds a named GameObject to a Scene at a position (local to the parent)

	CaledonEngine::GameObject* FindByName(const CaledonEngine::Scene& scene, std::string_view name);		// Returns the first GameObject with the name (searching children too), or nullptr

	/*--------------------------------------------------------------------------------------------------
	| TempFolder
	| ------------------------------------
	| Role:
	|	Gives a test a private, empty folder on disk.
	|
	| Responsibility:
	|	Creates a uniquely named folder under the system temp folder (CaledonTests/<test name>) and
	|	deletes it, with everything in it, when the test ends.
	--------------------------------------------------------------------------------------------------*/
	class TempFolder
	{
	private:
		std::filesystem::path m_path;																		// The folder, or empty if it couldn't be made

	public:
		TempFolder();																						// Constructor: makes the folder
		~TempFolder();																						// Destructor: removes the folder
		TempFolder(const TempFolder&) = delete;																// Prevent copy-construction
		TempFolder& operator=(const TempFolder&) = delete;													// Prevent copy-assignment

		const std::filesystem::path& Path() const noexcept		{ return m_path; }							// Returns the folder
	};

	/*--------------------------------------------------------------------------------------------------
	| FakeTexture
	| ------------------------------------
	| Role:
	|	Stands in for a GPU texture or render target in rendering tests.
	|
	| Responsibility:
	|	Reports a fixed size and uses its own address as the native handle.
	--------------------------------------------------------------------------------------------------*/
	class FakeTexture final : public CaledonEngine::Texture
	{
	private:
		int m_width;																						// Width in pixels
		int m_height;																						// Height in pixels

	public:
		FakeTexture(int width, int height) : m_width{ width }, m_height{ height } { }						// Constructor

		int GetWidth() const override			{ return m_width; }											// Returns the width
		int GetHeight() const override			{ return m_height; }										// Returns the height
		void* GetNativeHandle() const override	{ return const_cast<FakeTexture*>(this); }					// Returns its own address
	};

	/*--------------------------------------------------------------------------------------------------
	| FakeRenderer
	| ------------------------------------
	| Role:
	|	Records what the RenderingSubsystem asks to draw, without a window or GPU.
	|
	| Responsibility:
	|	Logs target, clear and clip calls in order, keeps every drawn quad, triangle, circle and
	|	rectangle, and reports the current target's size (or a 1280x720 window) as the output size.
	|	Creates FakeTextures as render targets.
	--------------------------------------------------------------------------------------------------*/
	class FakeRenderer final : public CaledonEngine::Renderer
	{
	public:
		struct Circle { CaledonEngine::Vector2f center; float radius; };

		std::vector<std::string> log;																		// "target", "window", "clear", "clearColor", "clip", "noclip" in call order
		std::vector<std::vector<CaledonEngine::Vector2f>> quads;											// Every quad's corners
		std::vector<std::vector<CaledonEngine::Vector2f>> triangles;										// Every triangle's corners
		std::vector<Circle> circles;																		// Every circle
		std::vector<CaledonEngine::RectFloat> rects;														// Every rectangle
		std::optional<CaledonEngine::RectInt> clip;															// The current clip rectangle
		CaledonEngine::Color clearColor{};																	// The last clear color
		CaledonEngine::Texture* pTarget = nullptr;															// The current render target (nullptr = the window)
		int targetsCreated = 0;																				// How many render targets were made

		void ClearRecords();																				// Forgets everything recorded

		bool Initialize(CaledonEngine::Window*) override		{ return true; }
		void Shutdown() noexcept override						{ }
		void Clear() override									{ log.push_back("clear"); }
		void Clear(const CaledonEngine::Color& color) override	{ clearColor = color; log.push_back("clearColor"); }
		void BeginFrame() override								{ }
		void EndFrame() override								{ }

		std::shared_ptr<CaledonEngine::Texture> CreateRenderTarget(int width, int height) override;
		void SetRenderTarget(CaledonEngine::Texture* pNewTarget) override;
		bool GetOutputSize(int& outWidth, int& outHeight) const override;
		void SetClipRect(const CaledonEngine::RectInt* pRect) override;

		void RenderTexture(CaledonEngine::Texture*, CaledonEngine::RectInt*, CaledonEngine::RectFloat*) override { }
		void RenderTextureRotated(CaledonEngine::Texture*, const CaledonEngine::RectInt*, const CaledonEngine::RectFloat&,
			float, const CaledonEngine::Vector2f&, bool, bool) override { }
		std::shared_ptr<CaledonEngine::Texture> CreateTexture(CaledonEngine::Image*) override { return nullptr; }
		void SetTextureColorMod(CaledonEngine::Texture*, uint8_t, uint8_t, uint8_t) override { }
		void SetTextureAlphaMod(CaledonEngine::Texture*, uint8_t) override { }

		void DrawRect(const CaledonEngine::RectFloat& rect, const CaledonEngine::Color&, bool) override;
		void DrawCircle(float centerX, float centerY, float radius, const CaledonEngine::Color&, bool) override;
		void DrawTriangle(const CaledonEngine::Vector2f& v1, const CaledonEngine::Vector2f& v2,
			const CaledonEngine::Vector2f& v3, const CaledonEngine::Color&, bool) override;
		void DrawQuad(const CaledonEngine::Vector2f& v1, const CaledonEngine::Vector2f& v2, const CaledonEngine::Vector2f& v3,
			const CaledonEngine::Vector2f& v4, const CaledonEngine::Color&, bool) override;
		void DrawCapsule(const CaledonEngine::Vector2f&, const CaledonEngine::Vector2f&, float, const CaledonEngine::Color&, bool) override { log.push_back("capsule"); }

		void* GetNativeHandle() const override					{ return nullptr; }
	};

	/*--------------------------------------------------------------------------------------------------
	| TestEngine
	| ------------------------------------
	| Role:
	|	Starts a headless engine the way the Editor and the player do, for tests that need
	|	subsystems.
	|
	| Responsibility:
	|	Registers Logging, Physics2D, ComponentRegistry and Scene subsystems (plus a Rendering
	|	subsystem around a FakeRenderer when asked), applying a project's physics settings and
	|	gravity when one is given, and initializes them in that order. Exposes each subsystem and
	|	shuts the engine down when the test ends.
	--------------------------------------------------------------------------------------------------*/
	class TestEngine
	{
	private:
		CaledonEngine::EngineManager m_engine;																// The engine
		bool m_isInitialized;																				// Whether Initialize succeeded

	public:
		CaledonEngine::LoggingSubsystem* pLogging = nullptr;												// Logging
		CaledonEngine::Physics2DSubsystem* pPhysics = nullptr;												// 2D physics
		CaledonEngine::ComponentRegistry* pRegistry = nullptr;												// Component types
		CaledonEngine::SceneSubsystem* pScenes = nullptr;													// Scenes
		CaledonEngine::RenderingSubsystem* pRendering = nullptr;											// Rendering, or nullptr without a renderer
		FakeRenderer* pRenderer = nullptr;																	// The fake behind pRendering, or nullptr

		explicit TestEngine(CaledonEngine::SimulationState state = CaledonEngine::SimulationState::Edit,
			const CaledonEngine::Project* pProject = nullptr, bool withRenderer = false);					// Constructor: registers and initializes the subsystems
		~TestEngine();																						// Destructor: shuts the engine down
		TestEngine(const TestEngine&) = delete;																// Prevent copy-construction
		TestEngine& operator=(const TestEngine&) = delete;													// Prevent copy-assignment

		bool IsInitialized() const noexcept		{ return m_isInitialized; }									// Returns whether every subsystem started
		CaledonEngine::EngineContext& Context()	{ return m_engine.Context(); }								// Returns the engine's context
	};
}
