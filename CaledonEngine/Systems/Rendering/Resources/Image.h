/*------------------------------
| File: Image.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <string>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Image
	| ------------------------------------
	| Role:
	|	Defines an abstract interface for image resources independently of the graphics platform.
	|
	| Responsibility:
	|	Provides access to an image's dimensions and its underlying platform-specific native handle.
	|	Allows rendering backends to work with image resources through a common interface without
	|	depending on a particular graphics API's image representation.
	--------------------------------------------------------------------------------------------------*/
	class Image
	{
	public:
		virtual ~Image() = default;							// Destructor

		virtual int GetW() const = 0;						// Get the width of the image
		virtual int GetH() const = 0;						// Get the height of the image
		virtual void* GetNativeHandle() const = 0;			// Get the native image handle (platform-specific)
	};
}