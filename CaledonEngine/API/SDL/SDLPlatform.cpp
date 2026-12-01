/*------------------------------
| File: SDLPlatform.cpp
| Author: Chandler Mays
------------------------------*/
#include "Systems/Platform/Platform.h"
#include "Systems/Serialization/JsonFile.h"

#include <SDL3/SDL.h>

#include <cstdio>

/*-------------------------------------
| --- Public Function Definitions --- |
-------------------------------------*/
/*--------------------------------------------------------------------------------------------------
| --- GetExecutableDirectory: Returns the folder the running executable is in. SDL_GetBasePath --- |
| ---                         works without SDL_Init and returns a UTF-8 path ending in a      --- |
| ---                         separator (https://wiki.libsdl.org/SDL3/SDL_GetBasePath)         --- |
--------------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Platform::GetExecutableDirectory()
{
	const char* pBasePath = SDL_GetBasePath();
	if (!pBasePath)
		return {};

	return JsonFile::PathFromText(pBasePath);
}

/*------------------------------------------------------------------------------------------------
| --- ShowErrorMessage: Shows a blocking error message box with no parent window, and prints --- |
| ---                   the message too in case no box can be shown                          --- |
| ---                   (https://wiki.libsdl.org/SDL3/SDL_ShowSimpleMessageBox)              --- |
------------------------------------------------------------------------------------------------*/
void CaledonEngine::Platform::ShowErrorMessage(const std::string& title, const std::string& message)
{
	std::fprintf(stderr, "%s: %s\n", title.c_str(), message.c_str());
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message.c_str(), nullptr);
}