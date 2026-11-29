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
	/*----------------------------------------------------------------------------------------------------
	| --- FileDialog: The system's Open File and Choose Folder dialogs (SDL3's, which use the native --- |
	| ---             Windows dialogs). They are asynchronous: Show* returns at once, and the chosen --- |
	| ---             path is collected with TakeResult on a later frame. SDL may call back on       --- |
	| ---             another thread, so the result is handed over under a mutex                     --- |
	----------------------------------------------------------------------------------------------------*/
	class FileDialog
	{
	private:
		struct SharedState;																				// Outlives the FileDialog if SDL calls back after it is gone
		std::shared_ptr<SharedState> m_pState;															// The pending dialog's result

		bool Begin();																					// Marks a dialog as open; false if one already is
		static void OnDialogClosed(void* userdata, const char* const* filelist, int filter);			// SDL's callback: stores the chosen path or the error

	public:
		FileDialog();																					// Constructor
		~FileDialog();																					// Destructor
		FileDialog(const FileDialog&) = delete;															// Prevent copy-construction
		FileDialog& operator=(const FileDialog&) = delete;												// Prevent copy-assignment
		FileDialog(FileDialog&&) = delete;																// Prevent move-construction
		FileDialog& operator=(FileDialog&&) = delete;													// Prevent move-assignment

		void ShowOpenFile(void* pNativeWindow, const char* filterName, const char* extension,
			const std::filesystem::path& startFolder);													// Asks for one existing file with the given extension (no dot)

		void ShowOpenFolder(void* pNativeWindow, const std::filesystem::path& startFolder);				// Asks for one folder

		bool IsOpen() const;																			// Checks if a dialog is waiting for the user
		std::optional<std::filesystem::path> TakeResult();												// Returns the chosen path once, after the user accepts (nullopt until then, or if cancelled)
		std::string TakeError();																		// Returns why the last dialog failed to open (empty if it didn't)
	};
}