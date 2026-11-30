/*------------------------------
| File: SDLRenderer.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Rendering/Renderer.h"

struct SDL_Renderer;

namespace CaledonEngine
{
	/*-----------------------------------------------------------------------------------------------
	| --- SDLRenderer: Implements the engine's rendering interface using SDL.                   --- |
	| ---               Renders textures and primitive geometry to the active target.           --- |
	-----------------------------------------------------------------------------------------------*/
	class SDLRenderer : public Renderer
	{
	private:
		SDL_Renderer* m_pRenderer;																		// Pointer to the SDL Renderer

	public:
		SDLRenderer();																					// Constructor
		virtual ~SDLRenderer() override;																// Destructor

		virtual bool Initialize(Window* pWindow) override;												// Prepares the SDL Renderer for use
		virtual void Shutdown() noexcept override;														// Cleans up the SDL Renderer
		virtual void Clear() override;																	// Clears the current render target
		virtual void Clear(const Color& color) override;												// Clears the current render target to a color
		virtual void BeginFrame() override;																// Prepares the SDL Renderer for a new frame
		virtual void EndFrame() override;																// Finalizes the rendering process for the current frame

		virtual std::shared_ptr<Texture> CreateRenderTarget(int width, int height) override;			// Creates an off-screen render target with the specified dimensions
		virtual void SetRenderTarget(Texture* pTarget) override;										// Sets the current render target to the default backbuffer
		virtual bool GetOutputSize(int& outWidth, int& outHeight) const override;						// Returns the size of the current render target, in pixels
		virtual void SetClipRect(const RectInt* pRect) override;										// Limits drawing to a rectangle of the current render target

		virtual void RenderTexture(Texture* pTexture, RectInt* pSrc, RectFloat* pDest) override;		// Renders a texture to the screen
		virtual void RenderTextureRotated(Texture* pTexture, const RectInt* pSrc, const RectFloat& dest,
			float angle, const Vector2f& center, bool flipHorizontal, bool flipVertical) override;		// Renders a texture rotated around a point (SDL_RenderTextureRotated)
		std::shared_ptr<Texture> CreateTexture(Image* pImage) override;									// Creates a Texture from a loaded Image

		virtual void SetTextureColorMod(Texture* pTexture, uint8_t r,
			uint8_t g, uint8_t b) override;																// Sets the color modulation for a texture

		virtual void SetTextureAlphaMod(Texture* pTexture, uint8_t a) override;							// Sets the alpha modulation for a texture

		virtual void DrawRect(const RectFloat& rect, const Color& color, bool filled) override;			// Draws a rectangle to the screen

		virtual void DrawCircle(float centerX, float centerY, float radius,
			const Color& color, bool filled) override;													// Draws a circle to the screen

		virtual void DrawTriangle(const Vector2f& v1, const Vector2f& v2,
			const Vector2f& v3, const Color& color, bool filled) override;								// Draws a triangle to the screen

		virtual void DrawQuad(const Vector2f& v1, const Vector2f& v2, const Vector2f& v3,
			const Vector2f& v4, const Color& color, bool filled) override;								// Draws a quad to the screen

		virtual void DrawCapsule(const Vector2f& a, const Vector2f& b, float radius,
			const Color& color, bool filled) override;													// Draws a capsule to the screen

		virtual void* GetNativeHandle() const override;													// Returns the native renderer handle
	};
}
