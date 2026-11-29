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

	/*------------------------------------------------------------------------------------------------------
	| --- InspectorPanel: Shows and edits the selected GameObjects: their name, tag, layer and active  --- |
	| ---                 flag, then each Component's properties from its descriptor. With several     --- |
	| ---                 objects selected it shows the Components they all share; a value that        --- |
	| ---                 differs is shown as mixed, and an edit applies to all of them as one step.   --- |
	| ---                                                                                              --- |
	| ---                 Every change is undoable. A drag is one command: the old values are taken    --- |
	| ---                 when the widget activates, the values change live, and the command is        --- |
	| ---                 recorded when the widget lets go. The Transform shows local values, or world --- |
	| ---                 ones (Position and Rotation editable, Scale read-only: it is lossy); files   --- |
	| ---                 always store local values                                                    --- |
	------------------------------------------------------------------------------------------------------*/
	class InspectorPanel
	{
	public:
		static constexpr const char* kWindowName = "Inspector";						// The panel's window title (and its docking ID)

	private:
		struct PendingEdit
		{
			std::string key;														// Which widget (component reference + property)
			std::string property;													// The descriptor property the command sets
			std::vector<ComponentRef> components;									// What it edits
			std::vector<CaledonEngine::PropertyValue> oldValues;					// The values when the edit began
		};

		struct PendingFieldEdit
		{
			std::string key;														// Which widget
			GameObjectFieldCommand::Field field;									// The GameObject field the command sets
			std::vector<std::uint64_t> objects;										// What it edits
			std::vector<CaledonEngine::PropertyValue> oldValues;					// The values when the edit began
		};

		SceneDocument& m_document;													// The open scene and its undo stack
		EditorSelection& m_selection;												// The shared selection
		const ProjectPanel& m_projectPanel;											// Lists the project's files for asset fields
		const CaledonEngine::ModuleSubsystem* m_pModule;							// Explains missing Components when the module didn't load (optional)
		const CaledonEngine::LayerRegistry* m_pLayers;								// Names the layers (optional)
		bool m_showWorldTransform;													// Shows world Position/Rotation/Scale instead of local ones
		std::optional<PendingEdit> m_edit;											// The property edit in progress (a drag or typing)
		std::optional<PendingFieldEdit> m_fieldEdit;								// The name or tag edit in progress
		char m_addFilter[64];														// The Add Component search text
		std::function<void()> m_pendingAction;										// An edit that changes Component lists (add, remove), run after drawing

		void DrawObjectHeader(const std::vector<CaledonEngine::GameObject*>& objects);		// Active flag, name, tag and layer
		void DrawComponents(const std::vector<CaledonEngine::GameObject*>& objects);		// Every Component the objects share, in the first one's order
		void DrawTransform(const std::vector<CaledonEngine::Component*>& transforms);		// The Transform, local or world
		void DrawMissing(const std::vector<CaledonEngine::Component*>& components);		// A Component whose type isn't loaded
		void DrawProperty(const CaledonEngine::PropertyDescriptor& property, const std::vector<CaledonEngine::Component*>& components);	// One property's widget
		void DrawAddComponent(const std::vector<CaledonEngine::GameObject*>& objects);		// The Add Component button and its menu

		void TrackEdit(const std::string& key, bool hasChanged, const CaledonEngine::PropertyDescriptor& property, const std::vector<CaledonEngine::Component*>& components,
			const std::vector<CaledonEngine::PropertyValue>& before, const std::function<void(CaledonEngine::Component&)>& applyLive);	// Applies a widget's change live and records it when it ends
		void CommitEdit();															// Records the property edit in progress as one command
		void TrackFieldEdit(const std::string& key, bool hasChanged, GameObjectFieldCommand::Field field, const std::vector<CaledonEngine::GameObject*>& objects,
			const std::vector<CaledonEngine::PropertyValue>& before, const CaledonEngine::PropertyValue& newValue);	// The same for a GameObject's name or tag
		void CommitFieldEdit();														// Records the field edit in progress as one command
		void ApplyNow(const CaledonEngine::PropertyDescriptor& property, const std::vector<CaledonEngine::Component*>& components, const CaledonEngine::PropertyValue& value);	// Sets a value on every Component as one command (clicks, drops, menus)

		void LoadSettings();														// Reads the Transform's Local/World choice
		void SaveSettings() const;													// Writes the Transform's Local/World choice

	public:
		InspectorPanel(SceneDocument& document, EditorSelection& selection, const ProjectPanel& projectPanel, const CaledonEngine::ModuleSubsystem* pModule, const CaledonEngine::LayerRegistry* pLayers);	// Constructor
		InspectorPanel(const InspectorPanel&) = delete;								// Prevent copy-construction
		InspectorPanel& operator=(const InspectorPanel&) = delete;					// Prevent copy-assignment

		void Draw(bool* pIsOpen);													// Draws the panel
	};
}
