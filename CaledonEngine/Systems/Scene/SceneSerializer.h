/*------------------------------
| File: SceneSerializer.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/*---------------------------------------------------------------------------------------------------------
| Scene files (JSON)
| ------------------------------------
| {
|     "formatVersion": 1,
|     "name": "Sandbox1",                                     <- LoadFromFile names the Scene after the file instead
|     "physics": { "gravity": [0, 1500] },                    <- optional; absent = the project's gravity
|     "gameObjects": [                                        <- flat list: parents always before children
|         {
|             "id": "8f3a0c27d1e44b90",                       <- 64-bit ID as 16 hex digits (exact in every JSON tool)
|             "parentId": "1b2c3d4e5f607182",                 <- absent at the scene root
|             "name": "Player", "tag": "Untagged", "layer": 0, "active": true,
|             "components": [
|                 { "type": "Transform", "active": true, "properties": { "Position": [640, 360], ... } },
|                 { "type": "CircleCollider2D", "active": true, "properties": { "Radius": 50, "FrictionCombine": "Average", ... } }
|             ]
|         }
|     ]
| }
|
| Values: Vector2 = [x, y], Color = [r, g, b, a] (0-255), Enum = the option's name. Transient properties
| (e.g. a RigidBody2D's velocity) are not written. Properties are applied in the order the type's
| descriptor lists them, not the file's order, so dependent setters (UseAutoMass before Mass) see the
| values they expect.
|
| Loading never fails over one bad value: a rejected value, an unknown property, an unknown type, a
| duplicate or missing ID, or an unknown parent is reported as a warning and the rest still loads.
| Unknown component types become a MissingComponent, which is written back unchanged on save.
---------------------------------------------------------------------------------------------------------*/
namespace CaledonEngine
{
	class Component;
	class ComponentRegistry;
	class GameObject;
	class LoggingSubsystem;
	class Scene;

	/*--------------------------------------------------------------------------------------------------
	| SceneSerializer
	| ------------------------------------
	| Role:
	|	Serializes Scenes, GameObjects, and Components to and from JSON.
	|
	| Responsibility:
	|	Saves and loads complete Scenes, GameObject hierarchy snapshots, and individual Component
	|	snapshots using the descriptors provided by the ComponentRegistry. Preserves GameObject
	|	identities and hierarchy relationships when loading, applies saved properties in descriptor
	|	order, and retains unknown Component types as MissingComponents so their serialized data is
	|	not lost. Reports invalid or unsupported data through warnings while allowing the remaining
	|	content to load. Tracks the asset root for validating AssetPath references and optionally
	|	logs warnings through the LoggingSubsystem. Loaded Scenes are not initialized; they must be
	|	added through the SceneSubsystem to receive their PhysicsScene2D.
	--------------------------------------------------------------------------------------------------*/
	class SceneSerializer
	{
	private:
		const ComponentRegistry& m_registry;																			// The descriptors used to save and load each Component type
		LoggingSubsystem* m_pLogging;																					// Where warnings are logged as well (optional)
		std::filesystem::path m_assetRoot;																				// The project root AssetPaths are checked against on load (empty = not checked)
		std::vector<std::string> m_warnings;																			// The warnings from the last save or load

		void Warn(std::string message);																					// Records a warning and logs it

	public:
		static constexpr int kFormatVersion = 1;																		// The scene file version this serializer writes (and the newest it reads)

		explicit SceneSerializer(const ComponentRegistry& registry, LoggingSubsystem* pLogging = nullptr);				// Constructor

		void SetAssetRoot(const std::filesystem::path& projectRoot);													// Checks AssetPaths against this project root on load, warning about missing files

		bool SaveToString(const Scene& scene, std::string& outText);													// Writes the Scene as JSON text (used for Play/Stop snapshots)
		bool SaveToFile(Scene& scene, const std::filesystem::path& path);												// Writes the Scene to a file, then records the path and marks it saved
		std::unique_ptr<Scene> LoadFromString(std::string_view text);													// Builds a Scene from JSON text; nullptr if it can't be read at all
		std::unique_ptr<Scene> LoadFromFile(const std::filesystem::path& path);											// Builds a Scene from a file and records its path; nullptr if it can't be read

		bool SaveGameObjectsToString(const std::vector<const GameObject*>& roots, std::string& outText);				// Writes GameObjects and everything under them (Editor snapshots: undo, duplicate)
		std::vector<GameObject*> LoadGameObjectsFromString(std::string_view text, Scene& scene,
			GameObject* pParent, int siblingIndex, bool keepIds);														// Builds a snapshot into a Scene under a parent at a sibling index; returns the new roots

		bool SaveComponentToString(const Component& component, std::string& outText);									// Writes one Component (for undoing Remove Component)
		Component* LoadComponentFromString(std::string_view text, GameObject& gameObject, int index);					// Adds a Component written by SaveComponentToString at a place in the list (-1 = last)

		const std::vector<std::string>& GetWarnings() const noexcept;													// Returns the warnings from the last save or load
	};
}