/*------------------------------
| File: AssetPath.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| --- AssetPath: How a scene, the project file or a Component refers to a file in the project: --- |
	| ---            a path relative to the project root with '/' separators ("Assets/Ball.png").  --- |
	| ---            It is stored as written (so files keep the case people typed) but compared    --- |
	| ---            case-insensitively, as Windows does. Every reference goes through this type,  --- |
	| ---            so a GUID (.meta file) identity can replace the path later in one place       --- |
	--------------------------------------------------------------------------------------------------*/
	class AssetPath
	{
	private:
		std::string m_path;																			// Normalized: '/' separators, no "." parts, no trailing '/' (a leading '/' marks a rooted, invalid path)

	public:
		AssetPath() = default;																		// Constructs an empty path
		explicit AssetPath(std::string_view text);													// Normalizes '\' to '/', drops "." parts, empty parts and trailing '/' (a leading separator is kept, so it stays invalid)

		const std::string& GetString() const noexcept;												// Returns the path as text (as written, normalized)
		bool IsEmpty() const noexcept;																// Checks if there is no path
		bool IsValid() const noexcept;																// Checks it is relative and stays inside the project (not empty, no "..", no drive, no leading '/' or '\', so no UNC path)

		std::string_view GetFileName() const noexcept;												// Returns the last part ("Ball.png")
		std::string GetStem() const;																// Returns the file name without its extension ("Ball")
		std::string GetExtension() const;															// Returns the extension with its dot (".png"; "" for none)
		bool HasExtension(std::string_view extension) const;										// Compares the extension case-insensitively (pass it with its dot)
		AssetPath GetParent() const;																// Returns the folder that holds it (empty for a top-level name)
		AssetPath operator/(std::string_view name) const;											// Returns a path inside this folder

		bool IsUnder(const AssetPath& folder) const;												// Checks if it is somewhere inside the folder (not the folder itself)
		bool IsSameOrUnder(const AssetPath& other) const;											// Checks if it is the other path, or inside it
		std::optional<AssetPath> Rebase(const AssetPath& from, const AssetPath& to) const;			// Replaces a leading 'from' with 'to' (for renames and moves); nullopt if it isn't under 'from'

		static bool EqualsNoCase(std::string_view a, std::string_view b) noexcept;					// Compares two strings ignoring ASCII case
		static bool LessNoCase(std::string_view a, std::string_view b) noexcept;					// Orders two strings ignoring ASCII case
	};

	bool operator==(const AssetPath& a, const AssetPath& b) noexcept;								// Compares case-insensitively
	bool operator!=(const AssetPath& a, const AssetPath& b) noexcept;								// Compares case-insensitively
	bool operator<(const AssetPath& a, const AssetPath& b) noexcept;								// Orders case-insensitively (for sorting and std::set)

	/*------------------------------------------------------------------------------------
	| --- AssetPathHash: Hashes an AssetPath case-insensitively (for unordered maps) --- |
	------------------------------------------------------------------------------------*/
	struct AssetPathHash
	{
		std::size_t operator()(const AssetPath& path) const noexcept;
	};
}
