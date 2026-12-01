/*------------------------------
| File: InspectorPanel.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Editor/EditorCommands.h"

#include "CaledonEngine/Systems/Reflection/ComponentTypeDescriptor.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace CaledonEngine
{
	class Component;
	class GameObject;
	class LayerRegistry;
	class ModuleSubsystem;
}

namespace CaledonEditor
{
	class EditorSelection;
	class ProjectPanel;
	class SceneDocument;

	/*--------------------------------------------------------------------------------------------------
	| InspectorPanel
	| ------------------------------------
	| Role:
	|	Displays and edits the properties of the selected GameObjects and their Components.
	|
	| Responsibility:
	|	Shows the selected GameObjects' active state, name, tag, and physics layer, followed by the
	|	Components shared by all selected objects. Generates property controls from each Component's
	|	descriptor, displaying mixed values when selected objects differ and applying edits across
	|	the selection. Supports editing standard property types, including asset paths with text input,
	|	Project panel drag-and-drop, and a file picker. Identifies MissingComponents and explains
	|	whether their types are unavailable because the game module failed to load or no longer
	|	registers them. Provides Component addition and removal, respecting registration rules and
	|	multiple-Component restrictions. Supports local and world Transform editing, keeping world
	|	Scale read-only because it cannot always be reconstructed exactly under parent transforms.
	|	Tracks live widget edits and records their original and final values as undoable commands when
	|	the interaction ends, grouping multi-object changes into compound commands. Defers Component
	|	list modifications until after drawing to avoid invalidating the Components being displayed.
	|	Persists the Transform's Local/World display preference in the project's Editor settings.
	--------------------------------------------------------------------------------------------------*/
	class InspectorPanel
	{
	public:
		static constexpr const char* kWindowName = "Inspector";																				// ImGui window name

	private:
		/*--------------------------------------------------------------------------------------------------
		| PendingEdit
		| ------------------------------------
		| Role:
		|	Stores a pending Component property edit made through the Inspector.
		|
		| Responsibility:
		|	Identifies the target Component and property, and retains the original and updated values
		|	needed to apply the edit and record it as an undoable command after the interaction ends.
		--------------------------------------------------------------------------------------------------*/
		struct PendingEdit
		{
			std::string key;																												// Identifies the widget being edited
			std::string property;																											// Name of the property being edited
			std::vector<ComponentRef> components;																							// Components being edited
			std::vector<CaledonEngine::PropertyValue> oldValues;																			// Values before the edit began
		};

		/*--------------------------------------------------------------------------------------------------
		| PendingFieldEdit
		| ------------------------------------
		| Role:
		|	Stores a pending GameObject field edit made through the Inspector.
		|
		| Responsibility:
		|	Identifies the target GameObject and field, and retains the original and updated values
		|	needed to apply the edit and record it as an undoable command after the interaction ends.
		--------------------------------------------------------------------------------------------------*/
		struct PendingFieldEdit
		{
			std::string key;																												// Identifies the widget being edited
			GameObjectFieldCommand::Field field;																							// GameObject field being edited
			std::vector<std::uint64_t> objects;																								// IDs of the GameObjects being edited
			std::vector<CaledonEngine::PropertyValue> oldValues;																			// Values before the edit began
		};

		SceneDocument& m_document;																											// Open Scene and its undo history
		EditorSelection& m_selection;																										// Selection shared with the other panels
		const ProjectPanel& m_projectPanel;																									// Project panel used to list asset files
		const CaledonEngine::ModuleSubsystem* m_pModule;																					// Game module subsystem, or nullptr
		const CaledonEngine::LayerRegistry* m_pLayers;																						// Physics layer names, or nullptr
		bool m_showWorldTransform;																											// Whether the Transform shows world values
		std::optional<PendingEdit> m_edit;																									// Property edit in progress, if any
		std::optional<PendingFieldEdit> m_fieldEdit;																						// Name or tag edit in progress, if any
		char m_addFilter[64];																												// Search text in the Add Component popup
		std::function<void()> m_pendingAction;																								// Component change to run after drawing

		void DrawObjectHeader(const std::vector<CaledonEngine::GameObject*>& objects);														// Draws the active, name, tag, and layer fields
		void DrawComponents(const std::vector<CaledonEngine::GameObject*>& objects);														// Draws the Components shared by every selected GameObject
		void DrawTransform(const std::vector<CaledonEngine::Component*>& transforms);														// Draws the Transform in local or world space
		void DrawMissing(const std::vector<CaledonEngine::Component*>& components);															// Draws a MissingComponent and why its type is unavailable
		void DrawProperty(const CaledonEngine::PropertyDescriptor& property, const std::vector<CaledonEngine::Component*>& components);		// Draws a property's control across the selection
		void DrawAddComponent(const std::vector<CaledonEngine::GameObject*>& objects);														// Draws the Add Component button and popup

		void TrackEdit(const std::string& key, bool hasChanged, const CaledonEngine::PropertyDescriptor& property,							// Applies a live property edit and records it when the widget is released
			const std::vector<CaledonEngine::Component*>& components, const std::vector<CaledonEngine::PropertyValue>& before,
			const std::function<void(CaledonEngine::Component&)>& applyLive);

		void CommitEdit();																													// Records the property edit in progress as an undoable command

		void TrackFieldEdit(const std::string& key, bool hasChanged, GameObjectFieldCommand::Field field,									// Applies a live name or tag edit and records it when the widget is released
			const std::vector<CaledonEngine::GameObject*>& objects, const std::vector<CaledonEngine::PropertyValue>& before,
			const CaledonEngine::PropertyValue& newValue);

		void CommitFieldEdit();																												// Records the name or tag edit in progress as an undoable command
		void ApplyNow(const CaledonEngine::PropertyDescriptor& property, const std::vector<CaledonEngine::Component*>& components,			// Sets a property across the selection as one undoable command
			const CaledonEngine::PropertyValue& value);

		void LoadSettings();																												// Reads the Local/World preference
		void SaveSettings() const;																											// Saves the Local/World preference

	public:
		InspectorPanel(SceneDocument& document, EditorSelection& selection, const ProjectPanel& projectPanel,								// Constructor
			const CaledonEngine::ModuleSubsystem* pModule, const CaledonEngine::LayerRegistry* pLayers);

		InspectorPanel(const InspectorPanel&) = delete;																						// Prevent copy-construction
		InspectorPanel& operator=(const InspectorPanel&) = delete;																			// Prevent copy-assignment

		void Draw(bool* pIsOpen);																											// Draws the Inspector and runs any pending Component change
	};
}