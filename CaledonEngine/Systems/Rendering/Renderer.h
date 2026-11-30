/*------------------------------
| File: Renderer.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Color.h"
#include "Utilities/Geometry/Rect.h"
#include "Utilities/Math/Vector2.h"

#include <memory>

namespace CaledonEngine
{
	class Window;
	class Texture;
	class Image;

	/*--------------------------------------------------------------------------------------------------
	| Renderer
	| ------------------------------------
	| Role:
	|	Defines an abstract interface for rendering graphics independently of the underlying
	|	rendering backend.
	|
	| Responsibility:
	|	Manages renderer initialization, shutdown, frame lifecycle, render targets, clipping, and
	|	output dimensions. Provides interfaces for texture rendering and modulation, primitive shape
	|	drawing, and access to the native renderer handle. Stores initialization error information
	|	for retrieval by the systems that manage the renderer.
	--------------------------------------------------------------------------------------------------*/
	class Renderer
	{
	protected:
		std::string m_lastError;																					// Error message for why the Initialize failed

	public:
		Renderer() = default;																						// Constructor
		virtual ~Renderer() = default;																				// Destructor
		Renderer(const Renderer&) = delete;																			// Prevent copy-construction
		Renderer& operator=(const Renderer&) = delete;																// Prevent copy-assignment
		Renderer(Renderer&&) = delete;																				// Prevent move-construction
		Renderer& operator=(Renderer&&) = delete;																	// Prevent move-assignment

		virtual bool Initialize(Window* pWindow) = 0;																// Prepares the Renderer for use
		virtual void Shutdown() noexcept = 0;																		// Cleans up the Renderer
		virtual void Clear() = 0;																					// Clears the current render target
		virtual void Clear(const Color& color) = 0;																	// Clears the current render target to a color (ignores the clip rectangle)
		virtual void BeginFrame() = 0;																				// Prepares the Renderer for a new frame
		virtual void EndFrame() = 0;																				// Finalizes the rendering process for the current frame

		virtual std::shared_ptr<Texture> CreateRenderTarget(int width, int height) = 0;								// Creates an off-screen render target
		virtual void SetRenderTarget(Texture* pTarget) = 0;															// Sets the current render target to the default backbuffer

		virtual bool GetOutputSize(int& outWidth, int& outHeight) const = 0;										// Returns the size of the current render target (the window when none is set), in pixels
		virtual void SetClipRect(const RectInt* pRect) = 0;															// Limits drawing to a rectangle of the current render target (nullptr = no limit)

		virtual void RenderTexture(Texture* pTexture, RectInt* pSrc, RectFloat* pDest) = 0;							// Renders a texture to the screen

		virtual void RenderTextureRotated(Texture* pTexture, const RectInt* pSrc, const RectFloat& dest,
			float angle, const Vector2f& center, bool flipHorizontal, bool flipVertical) = 0;						// Renders a texture rotated (degrees, clockwise on screen) around a point relative to dest's top-left

		virtual std::shared_ptr<Texture> CreateTexture(Image* pImage) = 0;											// Creates a Texture from a loaded Image

		virtual void SetTextureColorMod(Texture* pTexture, uint8_t r,
			uint8_t g, uint8_t b) = 0;																				// Sets the color modulation for a texture

		virtual void SetTextureAlphaMod(Texture* pTexture, uint8_t a) = 0;											// Sets the alpha modulation for a texture

		virtual void DrawRect(const RectFloat& rect, const Color& color, bool filled) = 0;							// Draws an outlined rectangle

		virtual void DrawCircle(float centerX, float centerY, float radius,
			const Color& color, bool filled) = 0;																	// Draws an outlined circle

		virtual void DrawTriangle(const Vector2f& v1, const Vector2f& v2,
			const Vector2f& v3, const Color& color, bool filled) = 0;												// Draws an outlined triangle

		virtual void DrawQuad(const Vector2f& v1, const Vector2f& v2, const Vector2f& v3,
			const Vector2f& v4, const Color& color, bool filled) = 0;												// Draws a quad from four corners (in order around the edge), so it can be rotated

		virtual void DrawCapsule(const Vector2f& a, const Vector2f& b, float radius,
			const Color& color, bool filled) = 0;																	// Draws a capsule: the segment from a to b swept by the radius

		virtual void* GetNativeHandle() const = 0;																	// Returns the native Renderer handle
		const std::string& GetLastError() const noexcept		{ return m_lastError; }								// Returns the reason the last operation failed
	};
}