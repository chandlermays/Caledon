/*------------------------------
| File: Texture.h
| Author: Chandler Mays
------------------------------*/
#pragma once

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Texture
	| ------------------------------------
	| Role:
	|	Defines an abstract interface for GPU or platform-backed texture resources independently of
	|	the rendering backend.
	|
	| Responsibility:
	|	Provides access to a texture's dimensions and its underlying platform-specific native handle.
	|	Allows rendering systems to work with texture resources through a common interface without
	|	depending on a particular graphics API's texture representation.
	--------------------------------------------------------------------------------------------------*/
	class Texture
	{
	public:
		virtual ~Texture() = default;						// Destructor

		virtual int GetWidth() const = 0;					// Returns the width of the texture
		virtual int GetHeight() const = 0;					// Returns the height of the texture

		virtual void* GetNativeHandle() const = 0;			// Returns the native texture handle
	};
}