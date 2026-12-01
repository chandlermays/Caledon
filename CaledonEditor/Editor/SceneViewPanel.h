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

	/*--------------------------------------------------------------------------------------------------
	| SceneViewPanel
	| ------------------------------------
	| Role:
	|	Provides the Editor's interactive 2D Scene view for inspecting and manipulating the open
	|	Scene.
	|
	| Responsibility:
	|	Renders the Scene through the RenderingSubsystem into a viewport-sized render target, using
	|	an independent EditorCamera for panning, cursor-centered zooming, and framing the current
	|	selection. Handles mouse and keyboard input for selecting GameObjects, additive selection,
	|	box selection, and moving selected objects along either axis or freely with optional grid
	|	snapping. Records completed moves as undoable commands and restores original positions when
	|	a move is cancelled. Draws Editor overlays for the world grid, camera bounds, Collider and
	|	Trigger shapes, selection outlines, GameObject icons, and the movement gizmo, with options
	|	for controlling their visibility. Supports picking and box-selecting both rendered sprites
	|	and icon-only GameObjects. Maintains separate camera settings for each Scene and persists
	|	the camera views, overlay preferences, Collider gizmo mode, and snapping configuration in
	|	the project's Editor settings. Tracks viewport focus so the Editor can coordinate input
	|	handling with other panels.
	--------------------------------------------------------------------------------------------------*/
	class SceneViewPanel
	{
	public:
		/*--------------------------------------------------------------------------------------------------
		| ColliderGizmos
		| ------------------------------------
		| Role:
		|	Defines which Collider and Trigger shapes are displayed as overlays in the Scene view.
		|
		| Responsibility:
		|	Provides options to hide all Collider gizmos, display only those belonging to selected
		|	GameObjects, or display every Collider gizmo in the Scene.
		--------------------------------------------------------------------------------------------------*/
		enum class ColliderGizmos
		{
			Off,
			Selected,
			All
		};

	private:
		/*--------------------------------------------------------------------------------------------------
		| Handle
		| ------------------------------------
		| Role:
		|	Identifies the movement gizmo handle under the cursor or currently being dragged.
		|
		| Responsibility:
		|	Distinguishes the horizontal axis, vertical axis, and free-movement handles, with a None
		|	value indicating that no handle is targeted.
		--------------------------------------------------------------------------------------------------*/
		enum class Handle
		{
			None,
			MoveX,
			MoveY,
			MoveFree
		};

		/*--------------------------------------------------------------------------------------------------
		| MouseAction
		| ------------------------------------
		| Role:
		|	Identifies the mouse interaction currently being performed in the Scene view.
		|
		| Responsibility:
		|	Tracks whether the viewport is idle, panning, waiting to distinguish a click from a drag,
		|	box-selecting, or moving selected GameObjects with the Transform gizmo.
		--------------------------------------------------------------------------------------------------*/
		enum class MouseAction
		{
			None,
			Pending,
			BoxSelect,
			Move,
			Pan
		};

		/*--------------------------------------------------------------------------------------------------
		| MoveEntry
		| ------------------------------------
		| Role:
		|	Stores the starting transform information for a GameObject being moved in the Scene view.
		|
		| Responsibility:
		|	Records the GameObject's ID, initial world position, and initial local position. Uses the
		|	world position to calculate movement during dragging and the local position to detect
		|	changes and restore the original transform when a move is cancelled.
		--------------------------------------------------------------------------------------------------*/
		struct MoveEntry
		{
			std::uint64_t id = 0;																										// ID of the GameObject being moved
			CaledonEngine::Vector2f startWorld;																							// World position when the move began
			CaledonEngine::Vector2f startLocal;																							// Local position when the move began
		};

		SceneDocument& m_document;																										// Open Scene and its undo history
		EditorSelection& m_selection;																									// Selection shared with the other panels
		CaledonEngine::RenderingSubsystem& m_rendering;																					// Rendering subsystem that draws the view
		EditorCamera m_camera;																											// Scene view camera
		std::shared_ptr<CaledonEngine::Texture> m_pTarget;																				// Render target the view is drawn into
		int m_targetWidth;																												// Width of the render target in pixels
		int m_targetHeight;
		const CaledonEngine::Scene* m_pCameraScene;																						// Scene the camera currently belongs to
		CaledonEngine::AssetPath m_cameraScenePath;																						// File of the Scene the camera belongs to
		CaledonEngine::Json m_savedCameras;																								// Saved camera views, keyed by Scene path
		bool m_showGrid;																												// Whether the grid is drawn
		bool m_showSelectionOutline;																									// Whether selection outlines are drawn
		bool m_showCameraBounds;																										// Whether camera bounds are drawn
		bool m_showIcons;																												// Whether GameObject icons are drawn
		ColliderGizmos m_colliderGizmos;																								// Which Collider gizmos are drawn
		bool m_isSnapping;																												// Whether moves snap to the grid
		float m_snapSize;																												// Snap grid size in world units
		bool m_isFocused;																												// Whether the panel was focused this frame
		MouseAction m_action;																											// Mouse interaction in progress
		int m_panButton;																												// Mouse button holding the pan
		Handle m_hoveredHandle;																											// Gizmo handle under the cursor
		Handle m_activeHandle;																											// Gizmo handle being dragged
		CaledonEngine::Vector2f m_pressPoint;																							// Viewport point where the left button went down
		CaledonEngine::Vector2f m_mousePoint;																							// Cursor position in the viewport
		CaledonEngine::Vector2f m_dragStartWorld;																						// World point where the move began
		CaledonEngine::Vector2f m_gizmoStartWorld;																						// Gizmo's world position when the move began
		std::vector<MoveEntry> m_moveEntries;																							// Starting positions of the GameObjects being moved
		std::vector<const CaledonEngine::SpriteComponent*> m_sprites;																	// Reused list of the Scene's drawn sprites

		void LoadSettings();																											// Reads overlay, snapping, and camera settings
		void SaveSettings();																											// Saves overlay, snapping, and camera settings
		void SyncCameraWithScene();																										// Switches to the saved camera when the open Scene changes
		void EnsureTarget(int width, int height);																						// Recreates the render target when the panel's size changes
		void DrawMenuBar();																												// Draws the Gizmos menu, snapping controls, and zoom level

		void HandleInput(const CaledonEngine::Scene& scene, const CaledonEngine::RectFloat& viewport, bool isHovered);					// Handles zooming, panning, selecting, moving, and framing
		void FinishClick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);									// Selects or toggles the GameObject under the cursor
		void FinishBoxSelect(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);								// Selects the GameObjects inside the box
		void BeginMove(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view, Handle handle);						// Records starting positions and begins dragging the gizmo
		void UpdateMove(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);									// Moves the GameObjects along the dragged handle, with snapping
		void EndMove(const CaledonEngine::Scene& scene);																				// Records the move as an undoable command
		void CancelMove(const CaledonEngine::Scene& scene);																				// Restores the GameObjects' starting positions
		void FrameSelection(const CaledonEngine::Scene& scene, const CaledonEngine::RectFloat& viewport);								// Fits the selection in the view

		CaledonEngine::GameObject* FindGizmoObject(const CaledonEngine::Scene& scene) const;											// Returns the GameObject the gizmo is drawn on
		Handle HitTestGizmo(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;							// Returns the gizmo handle under the cursor
		std::uint64_t Pick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);									// Returns the GameObject under the cursor, or 0
		std::vector<std::uint64_t> FindInBox(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);				// Returns the GameObjects inside the selection box

		void DrawOverlays(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,													// Draws every enabled overlay
			const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view);

		void DrawGrid(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,														// Draws the world grid and axes
			const CaledonEngine::CameraView2D& view) const;

		void DrawCameraBounds(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,												// Draws each camera's view area
			const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;

		void DrawColliders(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,													// Draws Collider and Trigger shapes
			const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;

		void DrawSelection(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,													// Draws outlines and pivots for the selection
			const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;

		void DrawIcons(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,														// Draws icons for GameObjects without a drawn sprite
			const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;

		void DrawGizmo(ImDrawList& drawList, const CaledonEngine::Vector2f& origin,														// Draws the movement gizmo
			const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view) const;

		void DrawSelectionBox(ImDrawList& drawList, const CaledonEngine::Vector2f& origin) const;										// Draws the box being dragged for box selection

	public:
		static constexpr const char* kWindowName = "Scene";																				// ImGui window name
		static constexpr const char* kSettingsSection = "sceneView";																	// Editor settings section for the Scene view
		static constexpr float kDefaultSnapSize = 0.25f;																				// Default snap grid size in world units

		SceneViewPanel(SceneDocument& document, EditorSelection& selection, CaledonEngine::RenderingSubsystem& rendering);				// Constructor
		~SceneViewPanel();																												// Destructor
		SceneViewPanel(const SceneViewPanel&) = delete;																					// Prevent copy-construction
		SceneViewPanel& operator=(const SceneViewPanel&) = delete;																		// Prevent copy-assignment

		void Draw(bool* pOpen);																											// Draws the Scene view and handles its input
		bool IsFocused() const noexcept;																								// Returns whether the panel is focused
		EditorCamera& GetCamera() noexcept;																								// Returns the Scene view camera
	};
}