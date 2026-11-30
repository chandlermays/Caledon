/*------------------------------
| File: Camera2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Camera/CameraView2D.h"
#include "Systems/Rendering/Color.h"
#include "Systems/Scene/Component.h"
#include "Utilities/Math/Vector2.h"

#include <memory>
#include <string>

namespace CaledonEngine
{
	class GameObject;
	class Scene;

	/*--------------------------------------------------------------------------------------------------
	| Camera2D
	| ------------------------------------
	| Role:
	|	Represents an orthographic 2D camera attached to a GameObject, defining the position, visible
	|	world area, and background color used when rendering the scene.
	|
	| Responsibility:
	|	Stores the camera's orthographic size, background color, and main-camera designation. Provides
	|	the camera's world position and view dimensions, constructs a CameraView2D for a viewport, and
	|	determines whether it can render. Also provides utilities for locating the scene's main camera
	|	and creating a default Main Camera GameObject.
	--------------------------------------------------------------------------------------------------*/
	class Camera2D : public Component
	{
	private:
		float m_orthographicSize;																				// Half the view's height, in world units
		Color m_backgroundColor;																				// The color its view is filled with before the scene is drawn
		bool m_isMain;																							// Whether it can be the scene's main camera

	public:
		static constexpr float kDefaultOrthographicSize = 5.0f;													// Unity's default: 10 units tall
		static constexpr float kMinOrthographicSize = 0.01f;													// The smallest half-height it accepts
		static constexpr Color kDefaultBackgroundColor{ 49, 77, 121, 255 };										// A dark blue, so an empty view is visibly a camera's
		static constexpr const char* kMainCameraName = "Main Camera";											// The name New Scene gives its camera
		static constexpr const char* kMainCameraTag = "MainCamera";												// The tag New Scene gives its camera

		Camera2D();																								// Constructor
		~Camera2D() override = default;																			// Destructor
		Camera2D(const Camera2D&) = delete;																		// Prevent copy-construction
		Camera2D& operator=(const Camera2D&) = delete;															// Prevent copy-assignment
		Camera2D(Camera2D&&) = delete;																			// Prevent move-construction
		Camera2D& operator=(Camera2D&&) = delete;																// Prevent move-assignment

		const std::string& GetTypeName() const override;														// Returns the type name of the Component

		float GetOrthographicSize() const noexcept;																// Returns half the view's height, in world units
		void SetOrthographicSize(float orthographicSize);														// Sets half the view's height (at least kMinOrthographicSize)
		const Color& GetBackgroundColor() const noexcept;														// Returns the color the view is filled with
		void SetBackgroundColor(const Color& color);															// Sets the color the view is filled with
		bool IsMain() const noexcept;																			// Checks if it can be the scene's main camera
		void SetMain(bool isMain);																				// Sets whether it can be the scene's main camera

		Vector2f GetPosition() const;																			// Returns its GameObject's world position (the view's center)
		Vector2f GetViewSize(float aspect) const;																// Returns the world size it shows for an aspect (width / height)
		CameraView2D MakeView(const RectFloat& viewport) const;													// Returns its view drawn into a viewport (the viewport's height fits 2 x orthographicSize)
		bool CanRender() const;																					// Checks that it and its GameObject are active and not waiting to be destroyed

		static Camera2D* FindMain(const Scene& scene, int* pOutCount = nullptr);								// Returns the scene's main camera (nullptr if none); pOutCount gets how many qualify
		static std::unique_ptr<GameObject> CreateMainCameraObject();											// Makes a "Main Camera" GameObject with a main Camera2D, at the origin
	};
}


//--------
// Properties
//--------
// nearClipPlane												:						near depth plane distance (useful for layer ordering and sorting, once implemented)
// farClipPlane													:						far depth plane distanec
// cullingMask													:						bitmask to selectively exclude or include specific GameObject layers from rendering
// 
//--------
// Public Methods
//--------
// WorldToScreenPoint(Vector2f worldPos)						:						converts global world coordinates into screen pixel coordinates (where 0,0 is bottom-left or top-left depending on the renderer setup)
// ScreenToWorldPoint(Vector2f screenPos)						:						converts screen pixel coordinates (i.e. mouse cursor clicks in CaledonEditor) into global world coordinates
// WorldToViewportPoint(Vector2f worldPos)						:						converts world space to normalized viewport space ( (0,0) to (1,1) )
// ViewportToWorldPoint(Vector2f viewportPos)					:						converts normalized viewport coordinates (0.0f to 1.0f) back into world space
// ScreenToViewportPoin(Vector2f screenPos)						:						converts screen pixel coordinates directly into normalized (0..1) viewport space
// ViewportToScreenPoint(Vector2f viewportPos)					:						converts normalized (0..1) viewport coordinates into screen pixel coordinates
// WorldToScreenSize(Vector2f worldSize)						:						calculates how many screen piels a given world unit dimension occupies
// ScreenToWorldSize(Vector2f pixelSize)						:						calculates how many world units a given screen pixel size represents
// GetOrthographicBounds()										:						returns a RectFloat representing the full world-space bounding box visible by the camera
// 
//--------
// Static Methods
//--------
// GetAllCameras(std::vector<Camera2D*>& outCameras)			:						fills a provided list with all currently active cameras in the scene
// 
//--------
// Messages (Event Callbacks)
//--------
// OnPreCull													:						called right before the camera evaluates scene objects against its cullingMask or orthographic bounds
// OnPreRender													:						called immediately before the camera begins rendering scene components to its target buffer
// OnPostRender													:						called immediately after the camera finishes rendering all objects to its target buffer
// OnRenderObject												:						callback sent to scene objects/components when the camera renders them
//
//--------
// Delegates
//--------
// CameraCallback												:						function signature/delegate type used to hook custom callbacks into lifecycle events (i.e. std::function<void(Camera2D*)>)