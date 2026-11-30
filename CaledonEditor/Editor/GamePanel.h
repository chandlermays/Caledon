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

	/*-------------------------------------------------------------------------------------------------
	| --- GamePanel: The Game view: the open scene through its main Camera2D, exactly as the      --- |
	| ---            player draws it (RenderingSubsystem::RenderMainCamera), letterboxed to the   --- |
	| ---            project's reference aspect inside its own render target. In Edit it previews --- |
	| ---            the main camera; it says so when the scene has no main camera, or several    --- |
	| ---                                                                                         --- |
	| ---            The game's input actions only read the keyboard and mouse while this panel   --- |
	| ---            is focused (the EditorSubsystem asks IsFocused each frame)                   --- |
	-------------------------------------------------------------------------------------------------*/
	class GamePanel
	{
	private:
		SceneDocument& m_document;																				// The open scene
		CaledonEngine::RenderingSubsystem& m_rendering;															// Draws the scene into the render target
		std::shared_ptr<CaledonEngine::Texture> m_pTarget;														// The render target the game is drawn into
		int m_targetWidth;																						// Its size, in pixels
		int m_targetHeight;
		bool m_isFocused;																						// Whether the panel had keyboard focus this frame

		void EnsureTarget(int width, int height);																// Remakes the render target if its size changed

	public:
		static constexpr const char* kWindowName = "Game";														// The window's title (and its ImGui ID, used by the layout)

		GamePanel(SceneDocument& document, CaledonEngine::RenderingSubsystem& rendering);						// Constructor
		GamePanel(const GamePanel&) = delete;																	// Prevent copy-construction
		GamePanel& operator=(const GamePanel&) = delete;														// Prevent copy-assignment

		void Draw(bool* pOpen);																					// Draws the panel (the game is only rendered while it is visible)
		bool IsFocused() const noexcept;																		// Checks if the panel had keyboard focus this frame
	};
}
