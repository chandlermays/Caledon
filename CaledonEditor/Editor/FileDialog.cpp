/*------------------------------
| File: FileDialog.cpp
| Author: Chandler Mays
------------------------------*/
#include "FileDialog.h"

#include "CaledonEngine/Utilities/FileSystem/PathText.h"

#include <SDL3/SDL.h>

#include <mutex>

/*--------------------------------------------------------------------------------------------------
| SharedState
| ------------------------------------
| Role:
|	Stores the state shared between the FileDialog and SDL's asynchronous completion callback.
|
| Responsibility:
|	Protects the dialog's open status, selected path, and error message with a mutex. Retains
|	the starting directory and filter strings for as long as SDL may reference them, allowing
|	the callback to safely publish its result even after the owning FileDialog is destroyed.
--------------------------------------------------------------------------------------------------*/
struct CaledonEditor::FileDialog::SharedState
{
	std::mutex mutex;														// Guards the fields below across threads
	bool isOpen = false;													// Whether a dialog is currently open
	std::optional<std::filesystem::path> result;							// Path the user accepted, if any
	std::string error;														// Error reported by SDL, if any
	std::string startFolder;												// Starting directory kept alive for SDL
	SDL_DialogFileFilter filter{};											// File filter passed to SDL
	std::string filterName;													// Filter's display name kept alive for SDL
	std::string filterPattern;												// Filter's extension pattern kept alive for SDL
};



/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*--------------------------------------------------------------------
| --- Constructor: Constructs the FileDialog with default values --- |
--------------------------------------------------------------------*/
CaledonEditor::FileDialog::FileDialog()
	: m_pState{ std::make_shared<SharedState>() }
{ }

/*------------------------------------------------------------------------------------------
| --- Destructor: Destroys the FileDialog; an open dialog keeps the shared state alive --- |
------------------------------------------------------------------------------------------*/
CaledonEditor::FileDialog::~FileDialog() = default;

/*------------------------------------------------------------------------------------------
| --- ShowOpenFile: Opens a native dialog for choosing a file with the given extension --- |
------------------------------------------------------------------------------------------*/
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
		m_pState->startFolder = startFolder.empty() ? std::string{} : CaledonEngine::PathText::ToText(startFolder);
		pStart = m_pState->startFolder.empty() ? nullptr : m_pState->startFolder.c_str();
	}

	auto* pHandle = new std::shared_ptr<SharedState>{ m_pState };
	SDL_ShowOpenFileDialog(&FileDialog::OnDialogClosed, pHandle, static_cast<SDL_Window*>(pNativeWindow), &m_pState->filter, 1, pStart, false);
}

/*---------------------------------------------------------------------
| --- ShowOpenFolder: Opens a native dialog for choosing a folder --- |
---------------------------------------------------------------------*/
void CaledonEditor::FileDialog::ShowOpenFolder(void* pNativeWindow, const std::filesystem::path& startFolder)
{
	if (!Begin())
		return;

	const char* pStart = nullptr;
	{
		std::lock_guard lock{ m_pState->mutex };
		m_pState->startFolder = startFolder.empty() ? std::string{} : CaledonEngine::PathText::ToText(startFolder);
		pStart = m_pState->startFolder.empty() ? nullptr : m_pState->startFolder.c_str();
	}

	auto* pHandle = new std::shared_ptr<SharedState>{ m_pState };
	SDL_ShowOpenFolderDialog(&FileDialog::OnDialogClosed, pHandle, static_cast<SDL_Window*>(pNativeWindow), pStart, false);
}

/*--------------------------------------------------
| --- IsOpen: Returns whether a dialog is open --- |
--------------------------------------------------*/
bool CaledonEditor::FileDialog::IsOpen() const
{
	std::lock_guard lock{ m_pState->mutex };
	return m_pState->isOpen;
}

/*--------------------------------------------------------------------
| --- TakeResult: Returns the accepted path once, then clears it --- |
--------------------------------------------------------------------*/
std::optional<std::filesystem::path> CaledonEditor::FileDialog::TakeResult()
{
	std::lock_guard lock{ m_pState->mutex };
	std::optional<std::filesystem::path> result = std::move(m_pState->result);
	m_pState->result.reset();
	return result;
}

/*--------------------------------------------------------------------
| --- TakeError: Returns the dialog's error once, then clears it --- |
--------------------------------------------------------------------*/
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
/*--------------------------------------------------------------------------
| --- Begin: Marks a dialog as open, returning false if one already is --- |
--------------------------------------------------------------------------*/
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

/*---------------------------------------------------------------------------------
| --- OnDialogClosed: Receives SDL's result and stores it in the shared state --- |
---------------------------------------------------------------------------------*/
void CaledonEditor::FileDialog::OnDialogClosed(void* userdata, const char* const* filelist, int /*filter*/)
{
	std::shared_ptr<SharedState>* pHandle = static_cast<std::shared_ptr<SharedState>*>(userdata);
	{
		SharedState& state = **pHandle;
		std::lock_guard lock{ state.mutex };
		state.isOpen = false;

		if (filelist == nullptr)
		{
			state.error = SDL_GetError();
		}
		else if (filelist[0] != nullptr)
		{
			state.result = CaledonEngine::PathText::FromText(filelist[0]);
		}
	}
	delete pHandle;
}