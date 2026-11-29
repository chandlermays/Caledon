/*------------------------------
| File: FileOperations.cpp
| Author: Chandler Mays
------------------------------*/
#include "FileOperations.h"

#include <format>
#include <system_error>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")
#endif

namespace
{
	/*----------------------------------------------------------------------------------
	| --- Describe: Turns a path into text for messages (UTF-8, system separators) --- |
	----------------------------------------------------------------------------------*/
	std::string Describe(const std::filesystem::path& path)
	{
		const std::u8string text = path.filename().u8string();
		return "'" + std::string{ text.begin(), text.end() } + "'";
	}
}

/*-------------------------------------------------
| --- CreateFolder: Makes a new, empty folder --- |
-------------------------------------------------*/
bool CaledonEditor::FileOperations::CreateFolder(const std::filesystem::path& folder, std::string& outError)
{
	std::error_code error;
	if (std::filesystem::exists(folder, error))
	{
		outError = Describe(folder) + " already exists";
		return false;
	}
	if (!std::filesystem::create_directory(folder, error))
	{
		outError = "Could not create " + Describe(folder) + ": " + error.message();
		return false;
	}
	return true;
}

/*---------------------------------------------------------------------------------------------------
| --- Rename: Renames or moves a file or folder. It refuses to replace anything else, but lets  --- |
| ---         a name change only its case ("ball.png" -> "Ball.png"), which Windows sees as the --- |
| ---         same file                                                                         --- |
---------------------------------------------------------------------------------------------------*/
bool CaledonEditor::FileOperations::Rename(const std::filesystem::path& from, const std::filesystem::path& to, std::string& outError)
{
	std::error_code error;
	if (std::filesystem::exists(to, error) && !std::filesystem::equivalent(from, to, error))
	{
		outError = Describe(to) + " already exists there";
		return false;
	}

	std::filesystem::rename(from, to, error);
	if (error)
	{
		outError = "Could not rename " + Describe(from) + ": " + error.message();
		return false;
	}
	return true;
}

/*----------------------------------------------------------------
| --- Copy: Copies a file, or a folder with everything in it --- |
----------------------------------------------------------------*/
bool CaledonEditor::FileOperations::Copy(const std::filesystem::path& from, const std::filesystem::path& to, std::string& outError)
{
	std::error_code error;
	if (std::filesystem::exists(to, error))
	{
		outError = Describe(to) + " already exists";
		return false;
	}

	std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, error);
	if (error)
	{
		outError = "Could not copy " + Describe(from) + ": " + error.message();
		return false;
	}
	return true;
}

/*--------------------------------------------------------------------------------------------------
| --- MoveToRecycleBin: Deletes through the Windows shell's IFileOperation with                --- |
| ---                   FOFX_RECYCLEONDELETE, so the file or folder can be restored. Elsewhere --- |
| ---                   (the headless tests) it is removed permanently                         --- |
--------------------------------------------------------------------------------------------------*/
bool CaledonEditor::FileOperations::MoveToRecycleBin(const std::filesystem::path& path, std::string& outError)
{
#ifdef _WIN32
	// FOF_NOCONFIRMATION skips the "are you sure" prompt, but on its own it would also delete permanently,
	// without asking, anything the Recycle Bin can't take (too large, a network or removable drive).
	// FOF_WANTNUKEWARNING brings back the prompt for exactly those cases
	//
	// COM may already be set up on this thread (SDL's file dialogs use it); only undo what this call did
	const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	const bool shouldUninitialize = SUCCEEDED(comResult);

	IFileOperation* pOperation = nullptr;
	IShellItem* pItem = nullptr;
	HRESULT result = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&pOperation));
	if (SUCCEEDED(result))
		result = pOperation->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE);

	if (SUCCEEDED(result))
		result = SHCreateItemFromParsingName(std::filesystem::absolute(path).make_preferred().c_str(), nullptr, IID_PPV_ARGS(&pItem));

	if (SUCCEEDED(result))
		result = pOperation->DeleteItem(pItem, nullptr);

	if (SUCCEEDED(result))
		result = pOperation->PerformOperations();

	BOOL wasAborted = FALSE;
	if (SUCCEEDED(result))
		result = pOperation->GetAnyOperationsAborted(&wasAborted);

	if (pItem)
		pItem->Release();

	if (pOperation)
		pOperation->Release();

	if (shouldUninitialize)
		CoUninitialize();

	if (SUCCEEDED(result) && wasAborted)
	{
		outError = Describe(path) + " was not deleted (it can't go to the Recycle Bin, and permanent deletion was declined)";
		return false;
	}
	if (FAILED(result))
	{
		outError = "Could not move " + Describe(path) + " to the Recycle Bin (HRESULT " + std::format("0x{:08X}", static_cast<unsigned long>(result)) + ")";
		return false;
	}
	return true;
#else
	std::error_code error;
	std::filesystem::remove_all(path, error);
	if (error)
	{
		outError = "Could not delete " + Describe(path) + ": " + error.message();
		return false;
	}
	return true;
#endif
}

/*--------------------------------------------------------------------------------------------
| --- ShowInExplorer: Opens Explorer with the file or folder selected (explorer /select) --- |
--------------------------------------------------------------------------------------------*/
bool CaledonEditor::FileOperations::ShowInExplorer(const std::filesystem::path& path)
{
#ifdef _WIN32
	const std::wstring arguments = L"/select,\"" + std::filesystem::absolute(path).make_preferred().wstring() + L"\"";
	const HINSTANCE result = ShellExecuteW(nullptr, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL);
	return reinterpret_cast<INT_PTR>(result) > 32;		// ShellExecute returns a value above 32 on success
#else
	(void)path;
	return false;
#endif
}

/*----------------------------------------------------------------------------------------------
| --- MakeUniquePath: Returns the path if it is free, else "Name 1.ext", "Name 2.ext", ... --- |
----------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::FileOperations::MakeUniquePath(const std::filesystem::path& wanted)
{
	std::error_code error;
	if (!std::filesystem::exists(wanted, error))
		return wanted;

	// A folder's whole name is its stem ("My.Folder" -> "My.Folder 1")
	const bool isFolder = std::filesystem::is_directory(wanted, error);
	const std::filesystem::path folder = wanted.parent_path();
	const std::filesystem::path stem = isFolder ? wanted.filename() : wanted.stem();
	const std::filesystem::path extension = isFolder ? std::filesystem::path{} : wanted.extension();
	for (int number = 1; ; ++number)
	{
		std::filesystem::path candidate = folder / stem;
		candidate += " " + std::to_string(number);
		candidate += extension;
		if (!std::filesystem::exists(candidate, error))
			return candidate;
	}
}