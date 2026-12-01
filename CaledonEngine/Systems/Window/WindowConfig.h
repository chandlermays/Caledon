/*------------------------------
| File: WindowConfig.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <string>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| WindowConfig
	| ------------------------------------
	| Role:
	|	Defines the initial configuration used when creating an engine window.
	|
	| Responsibility:
	|	Stores the window's title, dimensions, fullscreen mode, and resizability settings. Provides
	|	default values for each property so a Window can be initialized with a consistent configuration
	|	without requiring every setting to be specified.
	--------------------------------------------------------------------------------------------------*/
	struct WindowConfig
	{
		std::string title = "Caledon Engine";								// The title of the window
		int width = 1280;													// The width of the window, in pixels
		int height = 720;													// The height of the window, in pixels
		bool isFullscreen = false;											// Opens the window in fullscreen mode
		bool isResizable = false;											// Lets the user resize the window by dragging its edges
	};
}
