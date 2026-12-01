/*------------------------------
| File: FileDialog.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| FileDialog
	| ------------------------------------
	| Role:
	|	Provides asynchronous native file and folder selection dialogs for the Editor.
	|
	| Responsibility:
	|	Opens SDL3 dialogs for selecting a single file with a specified extension or a folder,
	|	optionally starting from a supplied directory. Tracks whether a dialog is open and exposes
	|	the accepted path or any error for retrieval on a later frame. Uses shared state protected
	|	by a mutex to safely transfer results from SDL's callback thread to the Editor thread, keeping
	|	dialog data and callback state alive even if the FileDialog itself is destroyed before the
	|	dialog completes. Returns accepted paths only once and distinguishes cancellation from errors.
	--------------------------------------------------------------------------------------------------*/
	class FileDialog
	{
	private:
		struct SharedState;																				// State shared with SDL's callback
		std::shared_ptr<SharedState> m_pState;															// Shared state, also held by an open dialog's callback

		bool Begin();																					// Marks a dialog as open, returning false if one already is
		static void OnDialogClosed(void* userdata, const char* const* filelist, int filter);			// Receives SDL's result and stores it in the shared state

	public:
		FileDialog();																					// Constructor
		~FileDialog();																					// Destructor
		FileDialog(const FileDialog&) = delete;															// Prevent copy-construction
		FileDialog& operator=(const FileDialog&) = delete;												// Prevent copy-assignment
		FileDialog(FileDialog&&) = delete;																// Prevent move-construction
		FileDialog& operator=(FileDialog&&) = delete;													// Prevent move-assignment

		void ShowOpenFile(void* pNativeWindow, const char* filterName, const char* extension,
			const std::filesystem::path& startFolder);													// Opens a native dialog for choosing a file with the given extension

		void ShowOpenFolder(void* pNativeWindow, const std::filesystem::path& startFolder);				// Opens a native dialog for choosing a folder

		bool IsOpen() const;																			// Returns whether a dialog is open
		std::optional<std::filesystem::path> TakeResult();												// Returns the accepted path once, then clears it
		std::string TakeError();																		// Returns the dialog's error once, then clears it
	};
}