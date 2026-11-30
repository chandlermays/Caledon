/*------------------------------
| File: SceneViewPanel.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Editor/EditorCamera.h"
#include "CaledonEngine/Systems/Assets/AssetPath.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"
#include "CaledonEngine/Utilities/Geometry/Rect.h"
#include "CaledonEngine/Utilities/Math/Vector2.h"

#include <cstdint>
#include <memory>
#include <vector>

struct ImDrawList;

namespace CaledonEngine
{
	class CameraView2D;
	class GameObject;
	class RenderingSubsystem;
	class Scene;
	class SpriteComponent;
	class Texture;
}

namespace CaledonEditor
{
	class EditorSelection;
	class SceneDocument;

	/*------------------------------------------------------------------------------------------------
	| --- SceneViewPanel: The Scene view. The open scene is drawn through the EditorCamera into  --- |
	| ---                 its own render target (remade when the panel's size changes), shown as --- |
	| ---                 an ImGui image, and the Editor's overlays are drawn over it with ImGui --- |
	| ---                 (so they never reach the game): a grid, selection outlines, colliders, --- |
	| ---                 camera bounds, icons for objects with no sprite, and the Move gizmo    --- |
	| ---                                                                                        --- |
	| ---                 Mouse: middle or right drag pans, the wheel zooms at the cursor, a     --- |
	| ---                 click selects the top-most object under it (Ctrl/Shift toggles), a     --- |
	| ---                 left drag on empty space box-selects (Ctrl/Shift adds), and the Move   --- |
	| ---                 gizmo's arrows or center square move the top-most selected objects     --- |
	| ---                 (one undo step on release; Escape cancels). Keys: F frames the         --- |
	| ---                 selection. The mouse only works over the image, keys only while the    --- |
	| ---                 panel is focused                                                       --- |
	| ---                                                                                        --- |
	| ---                 Its settings (the Gizmos menu, snapping and each scene's camera) are   --- |
	| ---                 kept in Library/EditorSettings.json ("sceneView")                      --- |
	------------------------------------------------------------------------------------------------*/
	class SceneViewPanel
	{
	public:
		enum class ColliderGizmos { Off, Selected, All };														// Which colliders are outlined

	private:
		enum class Handle { None, MoveX, MoveY, MoveFree };														// A part of the Move gizmo
		enum class MouseAction { None, Pending, BoxSelect, Move, Pan };											// What the mouse is doing (Pending = pressed, not dragged yet)

		struct MoveEntry
		{
			std::uint64_t id = 0;																				// The GameObject being moved
			CaledonEngine::Vector2f startWorld;																	// Its world position when the drag began
			CaledonEngine::Vector2f startLocal;																	// Its local position then (the undo value)
		};

		SceneDocument& m_document;																				// The open scene
		EditorSelection& m_selection;																			// The selected GameObjects (shared with the Hierarchy and the Inspector)
		CaledonEngine::RenderingSubsystem& m_rendering;															// Draws the scene into the render target
		EditorCamera m_camera;																					// The view's camera
		std::shared_ptr<CaledonEngine::Texture> m_pTarget;														// The render target the scene is drawn into
		int m_targetWidth;																						// Its size, in pixels
		int m_targetHeight;
		const CaledonEngine::Scene* m_pCameraScene;																// The scene the camera belongs to (another one swaps the camera)
		CaledonEngine::AssetPath m_cameraScenePath;																// That scene's file (empty = untitled, not remembered)
		CaledonEngine::Json m_savedCameras;																		// Each scene's camera, by its AssetPath
		bool m_showGrid;																						// Gizmos: the grid
		bool m_showSelectionOutline;																			// Gizmos: outlines of the selected objects' sprites
		bool m_showCameraBounds;																				// Gizmos: what each Camera2D sees
		bool m_showIcons;																						// Gizmos: icons for objects without a sprite (empties, cameras)
		ColliderGizmos m_colliderGizmos;																		// Gizmos: which colliders are outlined
		bool m_isSnapping;																						// Moves snap to the grid (Ctrl snaps while held, too)
		float m_snapSize;																						// The snapping grid's size, in units
		bool m_isFocused;																						// Whether the panel had keyboard focus this frame
		MouseAction m_action;																					// What the mouse is doing
		int m_panButton;																						// The ImGuiMouseButton panning (1 right, 2 middle)
		Handle m_hoveredHandle;																					// The gizmo part under the cursor
		Handle m_activeHandle;																					// The gizmo part being dragged
		CaledonEngine::Vector2f m_pressPoint;																	// Where the left button went down, in image pixels
		CaledonEngine::Vector2f m_mousePoint;																	// The cursor, in image pixels
		CaledonEngine::Vector2f m_dragStartWorld;																// The cursor's world point when a move began
		CaledonEngine::Vector2f m_gizmoStartWorld;																// The gizmo's world position when a move began
		std::vector<MoveEntry> m_moveEntries;																	// The objects a move is moving
		std::vector<const CaledonEngine::SpriteComponent*> m_sprites;											// Scratch: the scene's sprites in draw order

		void LoadSettings();																					// Reads the "sceneView" settings
		void SaveSettings();																					// Writes the "sceneView" settings (the current camera included)
		void SyncCameraWithScene();																				// Swaps cameras when another scene opens (a renamed or saved scene keeps its camera)
		void EnsureTarget(int width, int height);																// Remakes the render target if its size changed
		void DrawMenuBar();																						// Draws the Gizmos menu and the snapping controls

		void HandleInput(const CaledonEngine::Scene& scene, const CaledonEngine::RectFloat& viewport, bool isHovered);	// Pans, zooms, frames, picks, box-selects and moves
		void FinishClick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);			// Selects what was clicked
		void FinishBoxSelect(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);		// Selects what the box touches
		void BeginMove(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view, Handle handle);	// Remembers where the objects started
		void UpdateMove(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);			// Moves the objects with the cursor (and snaps)
		void EndMove(const CaledonEngine::Scene& scene);														// Records the move as one undo step
		void CancelMove(const CaledonEngine::Scene& scene);														// Puts the objects back
		void FrameSelection(const CaledonEngine::Scene& scene, const CaledonEngine::RectFloat& viewport);		// Zooms to the selected objects (F)

		CaledonEngine::GameObject* FindGizmoObject(const CaledonEngine::Scene& scene) const;					// Returns the object the Move gizmo sits on (nullptr = none)
		Handle HitTestGizmo(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;	// Returns the gizmo part under the cursor
		std::uint64_t Pick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);			// Returns the top-most object under the cursor (0 = none)
		std::vector<std::uint64_t> FindInBox(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);	// Returns the objects the selection box touches

		void DrawOverlays(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);	// Draws every overlay over the image
		void DrawGrid(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::CameraView2D& view) const;										// Draws the grid and the axes
		void DrawCameraBounds(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;	// Draws what each Camera2D sees
		void DrawColliders(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;	// Draws the collider outlines
		void DrawSelection(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;	// Draws the selected sprites' outlines and pivots
		void DrawIcons(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;		// Draws icons for objects without a sprite
		void DrawGizmo(ImDrawList& drawList, const CaledonEngine::Vector2f& origin, const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;		// Draws the Move gizmo
		void DrawSelectionBox(ImDrawList& drawList, const CaledonEngine::Vector2f& origin) const;																		// Draws the box while box-selecting

	public:
		static constexpr const char* kWindowName = "Scene";														// The window's title (and its ImGui ID, used by the layout)
		static constexpr const char* kSettingsSection = "sceneView";											// Its section in Library/EditorSettings.json
		static constexpr float kDefaultSnapSize = 0.25f;														// The snapping grid's size until one is chosen, in units

		SceneViewPanel(SceneDocument& document, EditorSelection& selection, CaledonEngine::RenderingSubsystem& rendering);	// Constructor (reads its settings)
		~SceneViewPanel();																						// Destructor (saves its settings)
		SceneViewPanel(const SceneViewPanel&) = delete;															// Prevent copy-construction
		SceneViewPanel& operator=(const SceneViewPanel&) = delete;												// Prevent copy-assignment

		void Draw(bool* pOpen);																					// Draws the panel (the scene is only rendered while it is visible)
		bool IsFocused() const noexcept;																		// Checks if the panel had keyboard focus this frame
		EditorCamera& GetCamera() noexcept;																		// Returns the view's camera
	};
}
