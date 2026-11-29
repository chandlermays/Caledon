/*------------------------------
| File: EditorCommands.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Systems/Reflection/ComponentTypeDescriptor.h"
#include "CaledonEngine/Utilities/Math/Vector2.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace CaledonEngine
{
	class Component;
	class ComponentRegistry;
	class GameObject;
	class LoggingSubsystem;
	class Scene;
}

/*---------------------------------------------------------------------------------------------------
| Undo/redo in the Editor
| ------------------------------------
| Every edit to the open scene is an EditorCommand pushed onto the SceneDocument's CommandHistory
| (the Command pattern: Gamma et al., "Design Patterns", 1994, Command; Nystrom, "Game Programming
| Patterns", ch. 2 "Command" - https://gameprogrammingpatterns.com/command.html).
|
| - Commands find their objects by GameObject ID (and a Component by its type name and which one of
|   that type it is), never by pointer, so they still work after an undo has rebuilt the objects.
| - Create and Delete keep a SceneSerializer snapshot of the subtree, its parent's ID and its sibling
|   index, so undoing a delete brings back the same IDs in the same place.
| - A drag is one command: the old value is captured when the widget activates, the value is applied
|   live, and the command is pushed (already applied) when the drag ends.
| - Several objects edited at once make one CompoundCommand, undone in reverse order.
---------------------------------------------------------------------------------------------------*/
namespace CaledonEditor
{
	/*-----------------------------------------------------------------------------------
	| --- CommandContext: What a command works on (the open scene and its registry) --- |
	-----------------------------------------------------------------------------------*/
	struct CommandContext
	{
		CaledonEngine::Scene& scene;																		// The open scene
		const CaledonEngine::ComponentRegistry& registry;													// The descriptors for properties and snapshots
		CaledonEngine::LoggingSubsystem* pLogging;															// Where snapshot warnings go (optional)
	};

	/*----------------------------------------------------------------------------------------------
	| --- ComponentRef: Names a Component without a pointer: its GameObject's ID, its type and --- |
	| ---               which one of that type it is (0 = the first)                           --- |
	----------------------------------------------------------------------------------------------*/
	struct ComponentRef
	{
		std::uint64_t objectId = 0;																			// The GameObject that holds it
		std::string typeName;																				// Its type name (GetTypeName)
		int occurrence = 0;																					// Which one of that type on the GameObject (0 = the first)

		static ComponentRef Of(const CaledonEngine::Component& component);									// Makes the reference for a Component
		CaledonEngine::Component* Resolve(const CaledonEngine::Scene& scene) const;							// Finds the Component again (nullptr if it is gone)
	};

	/*----------------------------------------------------------------------------
	| --- EditorCommand: One undoable edit (Apply does it, Revert undoes it) --- |
	----------------------------------------------------------------------------*/
	class EditorCommand
	{
	public:
		virtual ~EditorCommand() = default;																	// Destructor

		virtual std::string GetName() const = 0;															// Returns what it does, for the Edit menu ("Undo Rename")
		virtual bool Apply(CommandContext& context) = 0;													// Does (or redoes) the edit; false if it couldn't
		virtual void Revert(CommandContext& context) = 0;													// Undoes the edit
	};

	/*----------------------------------------------------------------------------------------------
	| --- CompoundCommand: Several commands as one step (applied in order, reverted backwards) --- |
	----------------------------------------------------------------------------------------------*/
	class CompoundCommand final : public EditorCommand
	{
	private:
		std::string m_name;																					// What the whole step does
		std::vector<std::unique_ptr<EditorCommand>> m_commands;												// The parts, in the order they apply

	public:
		explicit CompoundCommand(std::string name);															// Constructor

		void Add(std::unique_ptr<EditorCommand> pCommand);													// Adds a part (applied after the ones before it)
		bool IsEmpty() const noexcept;																		// Checks if it has no parts

		std::string GetName() const override;																// Returns what the whole step does
		bool Apply(CommandContext& context) override;														// Applies every part (undoing the done ones if one fails)
		void Revert(CommandContext& context) override;														// Reverts every part, last first
	};

	/*-------------------------------------------------------------------------------------
	| --- PropertyCommand: Sets one Component property through its descriptor's Set() --- |
	-------------------------------------------------------------------------------------*/
	class PropertyCommand final : public EditorCommand
	{
	private:
		ComponentRef m_component;																			// The Component
		std::string m_property;																				// The property's name
		CaledonEngine::PropertyValue m_oldValue;															// The value to go back to
		CaledonEngine::PropertyValue m_newValue;															// The value to set

		bool SetValue(CommandContext& context, const CaledonEngine::PropertyValue& value) const;			// Writes a value through the descriptor

	public:
		PropertyCommand(ComponentRef component, std::string property,
			CaledonEngine::PropertyValue oldValue, CaledonEngine::PropertyValue newValue);					// Constructor

		std::string GetName() const override;																// Returns "Change <Property>"
		bool Apply(CommandContext& context) override;														// Sets the new value
		void Revert(CommandContext& context) override;														// Sets the old value
	};

	/*----------------------------------------------------------------------------------------
	| --- GameObjectFieldCommand: Changes a GameObject's name, tag, layer or active flag --- |
	----------------------------------------------------------------------------------------*/
	class GameObjectFieldCommand final : public EditorCommand
	{
	public:
		enum class Field { Name, Tag, Layer, Active };														// What changes

	private:
		std::uint64_t m_objectId;																			// The GameObject
		Field m_field;																						// What changes
		CaledonEngine::PropertyValue m_oldValue;															// std::string (Name, Tag), int (Layer) or bool (Active)
		CaledonEngine::PropertyValue m_newValue;															// The same kind as the old value

		bool SetValue(CommandContext& context, const CaledonEngine::PropertyValue& value) const;			// Writes a value into the field

	public:
		GameObjectFieldCommand(std::uint64_t objectId, Field field,
			CaledonEngine::PropertyValue oldValue, CaledonEngine::PropertyValue newValue);					// Constructor

		std::string GetName() const override;																// Returns "Rename", "Change Tag", "Change Layer" or "Set Active"
		bool Apply(CommandContext& context) override;														// Sets the new value
		void Revert(CommandContext& context) override;														// Sets the old value
	};

	/*-----------------------------------------------------------------------------------
	| --- ComponentActiveCommand: Turns a Component on or off (its header checkbox) --- |
	-----------------------------------------------------------------------------------*/
	class ComponentActiveCommand final : public EditorCommand
	{
	private:
		ComponentRef m_component;																			// The Component
		bool m_isActive;																					// The state to set (Revert sets the opposite)

	public:
		ComponentActiveCommand(ComponentRef component, bool isActive);										// Constructor

		std::string GetName() const override;																// Returns "Enable <Type>" or "Disable <Type>"
		bool Apply(CommandContext& context) override;														// Sets the new state
		void Revert(CommandContext& context) override;														// Sets the old state
	};

	/*-----------------------------------------------------------------------------------------------
	| --- CreateObjectsCommand: Builds a snapshot's GameObjects under a parent at a sibling     --- |
	| ---                       index (Create Empty, Duplicate). The first Apply can give fresh --- |
	| ---                       IDs; it then re-snapshots, so redo brings back the same IDs     --- |
	-----------------------------------------------------------------------------------------------*/
	class CreateObjectsCommand final : public EditorCommand
	{
	private:
		std::string m_name;																					// What it does ("Create Empty", "Duplicate")
		std::string m_snapshot;																				// The GameObjects to build (SceneSerializer::SaveGameObjectsToString)
		std::uint64_t m_parentId;																			// Where they go (0 = the scene's roots)
		int m_siblingIndex;																					// Where among the siblings (-1 = last)
		bool m_useFreshIds;																					// Gives new IDs on the first Apply (Duplicate)
		std::vector<std::uint64_t> m_createdIds;															// The roots it made, removed again by Revert

	public:
		CreateObjectsCommand(std::string name, std::string snapshot, std::uint64_t parentId,
			int siblingIndex, bool useFreshIds);															// Constructor

		const std::vector<std::uint64_t>& GetCreatedIds() const noexcept;									// Returns the roots it made (after Apply), for selecting them

		std::string GetName() const override;																// Returns what it does
		bool Apply(CommandContext& context) override;														// Builds the GameObjects
		void Revert(CommandContext& context) override;														// Destroys them again
	};

	/*-------------------------------------------------------------------------------------------
	| --- DeleteObjectsCommand: Destroys GameObjects (and everything under them), keeping a --- |
	| ---                       snapshot of each with its parent and sibling index, so undo --- |
	| ---                       brings them back with the same IDs, in the same places      --- |
	-------------------------------------------------------------------------------------------*/
	class DeleteObjectsCommand final : public EditorCommand
	{
	private:
		struct Entry
		{
			std::uint64_t id = 0;																			// The deleted root
			std::uint64_t parentId = 0;																		// Its parent (0 = a scene root)
			int siblingIndex = -1;																			// Its place among its siblings
			std::string snapshot;																			// It and everything under it
		};

		std::vector<std::uint64_t> m_ids;																	// The roots to delete (top-most only)
		std::vector<Entry> m_entries;																		// Their snapshots (taken by Apply)

	public:
		explicit DeleteObjectsCommand(std::vector<std::uint64_t> ids);										// Constructor

		std::string GetName() const override;																// Returns "Delete"
		bool Apply(CommandContext& context) override;														// Snapshots, then destroys at once
		void Revert(CommandContext& context) override;														// Rebuilds them, first places first
	};

	/*------------------------------------------------------------------------------------------------
	| --- ReparentCommand: Moves a GameObject under another parent and/or to another sibling     --- |
	| ---                  index, keeping its world pose. Both local poses are stored, so undo   --- |
	| ---                  puts it back exactly (no floating-point drift from world round trips) --- |
	------------------------------------------------------------------------------------------------*/
	class ReparentCommand final : public EditorCommand
	{
	private:
		struct LocalPose
		{
			CaledonEngine::Vector2f position;																// Local position
			float rotation = 0.0f;																			// Local rotation (degrees)
			CaledonEngine::Vector2f scale;																	// Local scale
		};

		std::uint64_t m_objectId;																			// The GameObject
		std::uint64_t m_newParentId;																		// Where it goes (0 = the scene's roots)
		int m_newIndex;																						// Its place there (-1 = last)
		std::uint64_t m_oldParentId;																		// Where it was (set by the first Apply)
		int m_oldIndex;																						// Its place there
		LocalPose m_oldPose;																				// Its local pose before
		LocalPose m_newPose;																				// Its local pose after (worked out by the first Apply)
		bool m_hasApplied;																					// Whether the first Apply has captured the poses

		static bool Move(CommandContext& context, CaledonEngine::GameObject& gameObject,
			std::uint64_t parentId, int index, const LocalPose* pPose);										// Moves it and sets the local pose (nullptr = keep the world pose)

	public:
		ReparentCommand(std::uint64_t objectId, std::uint64_t newParentId, int newIndex);					// Constructor

		std::string GetName() const override;																// Returns "Move"
		bool Apply(CommandContext& context) override;														// Moves it to the new place
		void Revert(CommandContext& context) override;														// Moves it back
	};

	/*---------------------------------------------------------------------------------------------
	| --- AddComponentCommand: Adds a new Component of a registered type (its default values) --- |
	---------------------------------------------------------------------------------------------*/
	class AddComponentCommand final : public EditorCommand
	{
	private:
		std::uint64_t m_objectId;																			// The GameObject
		std::string m_typeName;																				// The type to add
		ComponentRef m_added;																				// The one it added (for Revert)

	public:
		AddComponentCommand(std::uint64_t objectId, std::string typeName);									// Constructor

		std::string GetName() const override;																// Returns "Add <Type>"
		bool Apply(CommandContext& context) override;														// Adds it (last in the list)
		void Revert(CommandContext& context) override;														// Removes it again
	};

	/*----------------------------------------------------------------------------------------------
	| --- RemoveComponentCommand: Removes a Component, keeping a snapshot and its place in the --- |
	| ---                         list, so undo puts the same values back in the same place    --- |
	----------------------------------------------------------------------------------------------*/
	class RemoveComponentCommand final : public EditorCommand
	{
	private:
		ComponentRef m_component;																			// The Component
		std::string m_snapshot;																				// Its values (taken by Apply)
		int m_listIndex;																					// Its place in the GameObject's list

	public:
		explicit RemoveComponentCommand(ComponentRef component);											// Constructor

		std::string GetName() const override;																// Returns "Remove <Type>"
		bool Apply(CommandContext& context) override;														// Snapshots, then removes at once
		void Revert(CommandContext& context) override;														// Rebuilds it in its old place
	};

	/*--------------------------------------------------------------------------------------------------------
	| --- CommandHistory: The undo/redo stack. Commands before the index are done; the ones after it can --- |
	| ---                 be redone until a new command replaces them. The save point is the index when  --- |
	| ---                 the scene was saved, so undoing back to it makes the scene clean again; if the --- |
	| ---                 save point's branch is replaced, it can't be reached any more (-1)             --- |
	--------------------------------------------------------------------------------------------------------*/
	class CommandHistory
	{
	private:
		std::vector<std::unique_ptr<EditorCommand>> m_commands;												// Every command, done and undone
		int m_index;																						// How many are done
		int m_savePoint;																					// The index when the scene was saved (-1 = unreachable)

	public:
		static constexpr std::size_t kMaxCommands = 500;													// The oldest commands are dropped past this

		CommandHistory();																					// Constructor

		bool Execute(std::unique_ptr<EditorCommand> pCommand, CommandContext& context);						// Applies a command and records it (false if it couldn't apply)
		void PushApplied(std::unique_ptr<EditorCommand> pCommand);											// Records a command whose edit is already applied (a finished drag)
		bool Undo(CommandContext& context);																	// Reverts the last done command
		bool Redo(CommandContext& context);																	// Re-applies the next undone command

		bool CanUndo() const noexcept;																		// Checks if there is something to undo
		bool CanRedo() const noexcept;																		// Checks if there is something to redo
		std::string GetUndoName() const;																	// Returns what Undo would undo ("" if nothing)
		std::string GetRedoName() const;																	// Returns what Redo would redo ("" if nothing)

		void MarkSaved() noexcept;																			// Records the current index as the save point
		bool IsAtSavePoint() const noexcept;																// Checks if the scene matches its file (as far as commands go)
		void Clear() noexcept;																				// Forgets every command (a scene was opened or created)
	};
}