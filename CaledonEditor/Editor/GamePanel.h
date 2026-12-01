/*------------------------------
| File: GamePanel.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <memory>

namespace CaledonEngine
{
	class RenderingSubsystem;
	class Texture;
}

namespace CaledonEditor
{
	class SceneDocument;

	/*--------------------------------------------------------------------------------------------------
	| GamePanel
	| ------------------------------------
	| Role:
	|	Provides the Editor's Game view, displaying the open Scene through its main Camera2D.
	|
	| Responsibility:
	|	Renders the Scene using the RenderingSubsystem's main-camera rendering path into a dedicated
	|	render target, recreating the target when the panel's dimensions change. Displays the rendered
	|	image across the available viewport and provides feedback when the Scene has no main camera
	|	or has multiple main cameras, identifying the first camera selected in Hierarchy order.
	|	Tracks whether the visible panel is focused so the EditorSubsystem can restrict gameplay
	|	keyboard and mouse input to the Game view. Renders only while the panel is visible.
	--------------------------------------------------------------------------------------------------*/
	class GamePanel
	{
	private:
		SceneDocument& m_document;																				// Open Scene to render
		CaledonEngine::RenderingSubsystem& m_rendering;															// Rendering subsystem that draws the main camera
		std::shared_ptr<CaledonEngine::Texture> m_pTarget;														// Render target the game view is drawn into
		int m_targetWidth;																						// Width of the render target in pixels
		int m_targetHeight;
		bool m_isFocused;																						// Whether the panel was focused this frame

		void EnsureTarget(int width, int height);																// Recreates the render target when the panel's size changes

	public:
		static constexpr const char* kWindowName = "Game";														// ImGui window name

		GamePanel(SceneDocument& document, CaledonEngine::RenderingSubsystem& rendering);						// Constructor
		GamePanel(const GamePanel&) = delete;																	// Prevent copy-construction
		GamePanel& operator=(const GamePanel&) = delete;														// Prevent copy-assignment

		void Draw(bool* pOpen);																					// Draws the game view through the Scene's main camera
		bool IsFocused() const noexcept;																		// Returns whether the panel is focused
	};
}