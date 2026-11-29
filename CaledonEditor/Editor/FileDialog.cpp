/*------------------------------
| File: FileDialog.cpp
| Author: Chandler Mays
------------------------------*/
#include "FileDialog.h"

#include "CaledonEngine/Systems/Serialization/JsonFile.h"

#include <SDL3/SDL.h>

#include <mutex>

/*--------------------------------------------------------------------------------------
| --- SharedState: What the SDL callback writes and the Editor reads on its thread --- |
--------------------------------------------------------------------------------------*/
struct CaledonEditor::FileDialog::SharedState
{
	std::mutex mutex;																// Guards everything below
	bool isOpen = false;															// A dialog is waiting for the user
	std::optional<std::filesystem::path> result;									// The accepted path, until it is taken
	std::string error;																// Why the dialog failed, until it is taken
	std::string startFolder;														// Kept alive for SDL while the dialog is open
	SDL_DialogFileFilter filter{};													// SDL requires the filter to stay valid until the callback
	std::string filterName;															// The text the filter points at
	std::string filterPattern;														// The text the filter points at
};

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*--------------------------------------------------------------------
| --- Constructor: Constructs the FileDialog with no dialog open --- |
--------------------------------------------------------------------*/
CaledonEditor::FileDialog::FileDialog()
	: m_pState{ std::make_shared<SharedState>() }
{
}

/*------------------------------------------------------------------------------------------
| --- Destructor: An open dialog keeps its own reference to the state, so this is safe --- |
------------------------------------------------------------------------------------------*/
CaledonEditor::FileDialog::~FileDialog() = default;

/*----------------------------------------------------------------------------------------------------
| --- ShowOpenFile: Asks for one existing file with the given extension (no dot, e.g. "caledon") --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::FileDialog::ShowOpenFile(void* pNativeWindow, const char* filterName, const char* extension, const std::filesystem::path& startFolder)
{
	if (!Begin())
		return;

	const char* pStart = nullptr;
	{
		std::lock_guard lock{ m_pState->mutex };
		m_pState->filterName = filterName;
		m_pState->filterPattern = extension;
		m_pState->filter = SDL_DialogFileFilter{ m_pState->filterName.c_str(), m_pState->filterPattern.c_str() };
		m_pState->startFolder = startFolder.empty() ? std::string{} : CaledonEngine::JsonFile::PathToText(startFolder);
		pStart = m_pState->startFolder.empty() ? nullptr : m_pState->startFolder.c_str();
	}

	auto* pHandle = new std::shared_ptr<SharedState>{ m_pState };
	SDL_ShowOpenFileDialog(&FileDialog::OnDialogClosed, pHandle, static_cast<SDL_Window*>(pNativeWindow), &m_pState->filter, 1, pStart, false);
}

/*---------------------------------------------
| --- ShowOpenFolder: Asks for one folder --- |
---------------------------------------------*/
void CaledonEditor::FileDialog::ShowOpenFolder(void* pNativeWindow, const std::filesystem::path& startFolder)
{
	if (!Begin())
		return;

	const char* pStart = nullptr;
	{
		std::lock_guard lock{ m_pState->mutex };
		m_pState->startFolder = startFolder.empty() ? std::string{} : CaledonEngine::JsonFile::PathToText(startFolder);
		pStart = m_pState->startFolder.empty() ? nullptr : m_pState->startFolder.c_str();
	}

	auto* pHandle = new std::shared_ptr<SharedState>{ m_pState };
	SDL_ShowOpenFolderDialog(&FileDialog::OnDialogClosed, pHandle, static_cast<SDL_Window*>(pNativeWindow), pStart, false);
}

/*------------------------------------------------------------
| --- IsOpen: Checks if a dialog is waiting for the user --- |
------------------------------------------------------------*/
bool CaledonEditor::FileDialog::IsOpen() const
{
	std::lock_guard lock{ m_pState->mutex };
	return m_pState->isOpen;
}

/*-----------------------------------------------------------------------------------------
| --- TakeResult: Returns the chosen path once, after the user accepts (else nullopt) --- |
-----------------------------------------------------------------------------------------*/
std::optional<std::filesystem::path> CaledonEditor::FileDialog::TakeResult()
{
	std::lock_guard lock{ m_pState->mutex };
	std::optional<std::filesystem::path> result = std::move(m_pState->result);
	m_pState->result.reset();
	return result;
}

/*------------------------------------------------------------------------------------
| --- TakeError: Returns why the last dialog failed to open (empty if it didn't) --- |
------------------------------------------------------------------------------------*/
std::string CaledonEditor::FileDialog::TakeError()
{
	std::lock_guard lock{ m_pState->mutex };
	std::string error = std::move(m_pState->error);
	m_pState->error.clear();
	return error;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*----------------------------------------------------------------
| --- Begin: Marks a dialog as open; false if one already is --- |
----------------------------------------------------------------*/
bool CaledonEditor::FileDialog::Begin()
{
	std::lock_guard lock{ m_pState->mutex };
	if (m_pState->isOpen)
		return false;

	m_pState->isOpen = true;
	m_pState->result.reset();
	m_pState->error.clear();
	return true;
}

/*---------------------------------------------------------------------------------------------------
| --- OnDialogClosed: SDL's callback. filelist is null on an error, empty on a cancel, else the --- |
| ---                 chosen paths (UTF-8). userdata is a heap copy of the shared pointer, so   --- |
| ---                 the state is still alive even if the FileDialog was destroyed             --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::FileDialog::OnDialogClosed(void* userdata, const char* const* filelist, int /*filter*/)
{
	std::shared_ptr<SharedState>* pHandle = static_cast<std::shared_ptr<SharedState>*>(userdata);
	{
		SharedState& state = **pHandle;
		std::lock_guard lock{ state.mutex };
		state.isOpen = false;

		if (filelist == nullptr)
			state.error = SDL_GetError();
		else if (filelist[0] != nullptr)
			state.result = CaledonEngine::JsonFile::PathFromText(filelist[0]);
	}
	delete pHandle;
}
