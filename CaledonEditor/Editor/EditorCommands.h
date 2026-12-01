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
| Reference:
| The Command pattern: Gamma et al., "Design Patterns", 1994, Command; Nystrom, "Game Programming
| Patterns", ch. 2 "Command" - https://gameprogrammingpatterns.com/command.html
---------------------------------------------------------------------------------------------------*/
namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| CommandContext
	| ------------------------------------
	| Role:
	|	Provides the shared context required by EditorCommands to modify the open Scene.
	|
	| Responsibility:
	|	Provides access to the Scene being edited and its ComponentRegistry for resolving Component
	|	types, properties, and serialized snapshots. Optionally provides the LoggingSubsystem for
	|	reporting warnings during serialization and deserialization operations.
	--------------------------------------------------------------------------------------------------*/
	struct CommandContext
	{
		CaledonEngine::Scene& scene;																		// Scene the commands operate on
		const CaledonEngine::ComponentRegistry& registry;													// Registry for resolving Component types and properties
		CaledonEngine::LoggingSubsystem* pLogging;															// Optional logger for serialization warnings
	};

	/*--------------------------------------------------------------------------------------------------
	| ComponentRef
	| ------------------------------------
	| Role:
	|	Identifies a Component independently of its memory address.
	|
	| Responsibility:
	|	Stores the owning GameObject's ID, the Component's type name, and its occurrence among
	|	Components of the same type on that GameObject. Creates references from existing Components
	|	and resolves them against a Scene, allowing commands to find Components again after undo
	|	operations rebuild their owning GameObjects.
	--------------------------------------------------------------------------------------------------*/
	struct ComponentRef
	{
		std::uint64_t objectId = 0;																			// ID of the owning GameObject
		std::string typeName;																				// Registered type name of the Component
		int occurrence = 0;																					// Index among same-type Components on the owner

		static ComponentRef Of(const CaledonEngine::Component& component);									// Creates a reference to an existing Component
		CaledonEngine::Component* Resolve(const CaledonEngine::Scene& scene) const;							// Finds the referenced Component in the Scene, or nullptr
	};

	/*--------------------------------------------------------------------------------------------------
	| EditorCommand
	| ------------------------------------
	| Role:
	|	Defines the abstract interface for an undoable Editor operation.
	|
	| Responsibility:
	|	Provides a common interface for identifying, applying, and reverting edits to a Scene.
	|	Derived commands implement their specific operation and retain the information necessary
	|	to reverse it or apply it again.
	--------------------------------------------------------------------------------------------------*/
	class EditorCommand
	{
	public:
		virtual ~EditorCommand() = default;																	// Virtual destructor

		virtual std::string GetName() const = 0;															// Returns the display name used for undo/redo
		virtual bool Apply(CommandContext& context) = 0;													// Applies the command, returning false on failure
		virtual void Revert(CommandContext& context) = 0;													// Undoes the command's changes
	};

	/*--------------------------------------------------------------------------------------------------
	| CompoundCommand
	| ------------------------------------
	| Role:
	|	Groups multiple EditorCommands into a single undoable operation.
	|
	| Responsibility:
	|	Owns an ordered collection of commands and applies them sequentially as one operation.
	|	If an application fails, reverts the commands that were already applied. Reverts successful
	|	operations in reverse order so dependent changes are undone correctly.
	--------------------------------------------------------------------------------------------------*/
	class CompoundCommand final : public EditorCommand
	{
	private:
		std::string m_name;																					// Display name for the grouped operation
		std::vector<std::unique_ptr<EditorCommand>> m_commands;												// Child commands in application order

	public:
		explicit CompoundCommand(std::string name);															// Constructor

		void Add(std::unique_ptr<EditorCommand> pCommand);													// Appends a command to the group, ignoring null
		bool IsEmpty() const noexcept;																		// Returns whether the group has no commands

		std::string GetName() const override;																// Returns the group's display name
		bool Apply(CommandContext& context) override;														// Applies each command in order, rolling back on failure
		void Revert(CommandContext& context) override;														// Reverts each command in reverse order
	};

	/*--------------------------------------------------------------------------------------------------
	| PropertyCommand
	| ------------------------------------
	| Role:
	|	Represents an undoable change to a registered Component property.
	|
	| Responsibility:
	|	Identifies the target Component and property, retaining the property's previous and new
	|	values. Applies and reverts the change through the property's descriptor, allowing the
	|	operation to work without depending on the Component's concrete type or memory address.
	--------------------------------------------------------------------------------------------------*/
	class PropertyCommand final : public EditorCommand
	{
	private:
		ComponentRef m_component;																			// Reference to the target Component
		std::string m_property;																				// Name of the property being changed
		CaledonEngine::PropertyValue m_oldValue;															// Value restored on revert
		CaledonEngine::PropertyValue m_newValue;															// Value set on apply

		bool SetValue(CommandContext& context, const CaledonEngine::PropertyValue& value) const;			// Writes a value through the property's descriptor

	public:
		PropertyCommand(ComponentRef component, std::string property,
			CaledonEngine::PropertyValue oldValue, CaledonEngine::PropertyValue newValue);					// Constructor

		std::string GetName() const override;																// Returns "Change" plus the property's display name
		bool Apply(CommandContext& context) override;														// Sets the new value
		void Revert(CommandContext& context) override;														// Restores the old value
	};

	/*--------------------------------------------------------------------------------------------------
	| GameObjectFieldCommand
	| ------------------------------------
	| Role:
	|	Represents an undoable change to a GameObject's built-in fields.
	|
	| Responsibility:
	|	Supports changing a GameObject's name, tag, physics layer, or active state. Stores the
	|	GameObject's ID and the previous and new field values so the change can be applied and
	|	reverted without retaining a direct pointer to the GameObject.
	--------------------------------------------------------------------------------------------------*/
	class GameObjectFieldCommand final : public EditorCommand
	{
	public:
		enum class Field
		{
			Name,
			Tag,
			Layer,
			Active
		};

	private:
		std::uint64_t m_objectId;																			// ID of the target GameObject
		Field m_field;																						// Built-in field being changed
		CaledonEngine::PropertyValue m_oldValue;															// Value restored on revert
		CaledonEngine::PropertyValue m_newValue;															// Value set on apply

		bool SetValue(CommandContext& context, const CaledonEngine::PropertyValue& value) const;			// Writes a value to the field after checking its type

	public:
		GameObjectFieldCommand(std::uint64_t objectId, Field field,
			CaledonEngine::PropertyValue oldValue, CaledonEngine::PropertyValue newValue);					// Constructor

		std::string GetName() const override;																// Returns a name based on the changed field
		bool Apply(CommandContext& context) override;														// Sets the new value
		void Revert(CommandContext& context) override;														// Restores the old value
	};

	/*--------------------------------------------------------------------------------------------------
	| ComponentActiveCommand
	| ------------------------------------
	| Role:
	|	Represents an undoable change to a Component's active state.
	|
	| Responsibility:
	|	Identifies the target Component and stores the state to apply. Enables or disables the
	|	Component and restores its previous state when the command is reverted.
	--------------------------------------------------------------------------------------------------*/
	class ComponentActiveCommand final : public EditorCommand
	{
	private:
		ComponentRef m_component;																			// Reference to the target Component
		bool m_isActive;																					// Active state set on apply

	public:
		ComponentActiveCommand(ComponentRef component, bool isActive);										// Constructor

		std::string GetName() const override;																// Returns "Enable" or "Disable" plus the type name
		bool Apply(CommandContext& context) override;														// Sets the Component's active state
		void Revert(CommandContext& context) override;														// Sets the opposite active state
	};

	/*--------------------------------------------------------------------------------------------------
	| CreateObjectsCommand
	| ------------------------------------
	| Role:
	|	Represents the creation of one or more GameObjects within a Scene hierarchy.
	|
	| Responsibility:
	|	Reconstructs GameObjects from a serialized snapshot under a specified parent and sibling
	|	index. Supports assigning fresh IDs during initial creation, then captures the resulting
	|	identities in an updated snapshot so subsequent redo operations restore the same GameObjects.
	|	Tracks the created root IDs so the operation can be reverted by destroying them.
	--------------------------------------------------------------------------------------------------*/
	class CreateObjectsCommand final : public EditorCommand
	{
	private:
		std::string m_name;																					// Display name for the operation
		std::string m_snapshot;																				// Serialized GameObjects to create
		std::uint64_t m_parentId;																			// ID of the parent, or 0 for the Scene root
		int m_siblingIndex;																					// Sibling index to insert at
		bool m_useFreshIds;																					// Whether to assign new IDs on the next apply
		std::vector<std::uint64_t> m_createdIds;															// IDs of the created root GameObjects

	public:
		CreateObjectsCommand(std::string name, std::string snapshot, std::uint64_t parentId,
			int siblingIndex, bool useFreshIds);															// Constructor

		const std::vector<std::uint64_t>& GetCreatedIDs() const noexcept;									// Returns the IDs of the created root GameObjects

		std::string GetName() const override;																// Returns the operation's display name
		bool Apply(CommandContext& context) override;														// Creates the GameObjects from the snapshot
		void Revert(CommandContext& context) override;														// Destroys the created GameObjects
	};

	/*--------------------------------------------------------------------------------------------------
	| DeleteObjectsCommand
	| ------------------------------------
	| Role:
	|	Represents the deletion of one or more GameObjects and their descendant hierarchies.
	|
	| Responsibility:
	|	Captures serialized snapshots of the selected root GameObjects, including their parent IDs
	|	and sibling indices, before destroying them. Restores the deleted hierarchies with their
	|	original identities and sibling positions when the command is reverted.
	--------------------------------------------------------------------------------------------------*/
	class DeleteObjectsCommand final : public EditorCommand
	{
	private:
		struct Entry
		{
			std::uint64_t id = 0;																			// ID of the deleted GameObject
			std::uint64_t parentId = 0;																		// ID of its parent, or 0 for the Scene root
			int siblingIndex = -1;																			// Its position among its siblings
			std::string snapshot;																			// Its serialized hierarchy
		};

		std::vector<std::uint64_t> m_ids;																	// IDs of the GameObjects to delete
		std::vector<Entry> m_entries;																		// Captured data for each deleted GameObject

	public:
		explicit DeleteObjectsCommand(std::vector<std::uint64_t> ids);										// Constructor

		std::string GetName() const override;																// Returns "Delete"
		bool Apply(CommandContext& context) override;														// Snapshots and destroys the GameObjects
		void Revert(CommandContext& context) override;														// Restores the GameObjects from their snapshots
	};

	/*--------------------------------------------------------------------------------------------------
	| ReparentCommand
	| ------------------------------------
	| Role:
	|	Represents moving a GameObject to a different parent or sibling position in the Scene hierarchy.
	|
	| Responsibility:
	|	Stores the target GameObject's original and destination parent IDs and sibling indices.
	|	Preserves the GameObject's world pose during the initial move, then records the resulting
	|	local pose for repeatable redo operations. Restores the original parent, sibling position,
	|	and local pose when reverted, avoiding floating-point drift from repeated world-space
	|	transform conversions.
	--------------------------------------------------------------------------------------------------*/
	class ReparentCommand final : public EditorCommand
	{
	private:
		struct LocalPose
		{
			CaledonEngine::Vector2f position;																// Local position
			float rotation = 0.0f;																			// Local rotation
			CaledonEngine::Vector2f scale;																	// Local scale
		};

		std::uint64_t m_objectId;																			// ID of the GameObject being moved
		std::uint64_t m_newParentId;																		// ID of the destination parent, or 0 for the Scene root
		int m_newIndex;																						// Destination sibling index
		std::uint64_t m_oldParentId;																		// ID of the original parent, or 0 for the Scene root
		int m_oldIndex;																						// Original sibling index
		LocalPose m_oldPose;																				// Local pose before the move
		LocalPose m_newPose;																				// Local pose after the first move
		bool m_hasApplied;																					// Whether the first move has been recorded

		static bool Move(CommandContext& context, CaledonEngine::GameObject& gameObject,
			std::uint64_t parentId, int index, const LocalPose* pPose);										// Reparents the GameObject, keeping its world pose or applying a local pose

	public:
		ReparentCommand(std::uint64_t objectId, std::uint64_t newParentId, int newIndex);					// Constructor

		std::string GetName() const override;																// Returns "Move"
		bool Apply(CommandContext& context) override;														// Moves the GameObject to its new parent and index
		void Revert(CommandContext& context) override;														// Moves the GameObject back and restores its pose
	};

	/*--------------------------------------------------------------------------------------------------
	| AddComponentCommand
	| ------------------------------------
	| Role:
	|	Represents adding a registered Component type to a GameObject.
	|
	| Responsibility:
	|	Creates a Component through the ComponentRegistry and attaches it to the target GameObject
	|	using its default values. Retains a ComponentRef to the newly added Component so the operation
	|	can be reverted by removing that same Component.
	--------------------------------------------------------------------------------------------------*/
	class AddComponentCommand final : public EditorCommand
	{
	private:
		std::uint64_t m_objectId;																			// ID of the target GameObject
		std::string m_typeName;																				// Registered type name of the Component to add
		ComponentRef m_added;																				// Reference to the added Component

	public:
		AddComponentCommand(std::uint64_t objectId, std::string typeName);									// Constructor

		std::string GetName() const override;																// Returns "Add" plus the type name
		bool Apply(CommandContext& context) override;														// Creates the Component and attaches it to the GameObject
		void Revert(CommandContext& context) override;														// Removes the added Component
	};

	/*--------------------------------------------------------------------------------------------------
	| RemoveComponentCommand
	| ------------------------------------
	| Role:
	|	Represents removing a Component from a GameObject.
	|
	| Responsibility:
	|	Captures the Component's serialized state and position in its owner's Component list before
	|	removing it. Restores the Component from its snapshot at the original list position when
	|	the command is reverted. Prevents removal of the GameObject's Transform Component.
	--------------------------------------------------------------------------------------------------*/
	class RemoveComponentCommand final : public EditorCommand
	{
	private:
		ComponentRef m_component;																			// Reference to the Component to remove
		std::string m_snapshot;																				// Serialized state of the removed Component
		int m_listIndex;																					// Position in the owner's Component list

	public:
		explicit RemoveComponentCommand(ComponentRef component);											// Constructor

		std::string GetName() const override;																// Returns "Remove" plus the type name
		bool Apply(CommandContext& context) override;														// Snapshots and removes the Component, refusing the Transform
		void Revert(CommandContext& context) override;														// Restores the Component at its original position
	};

	/*--------------------------------------------------------------------------------------------------
	| CommandHistory
	| ------------------------------------
	| Role:
	|	Manages the undo and redo history for edits made to a Scene in the Editor.
	|
	| Responsibility:
	|	Stores applied and reverted EditorCommands in execution order, supporting command execution,
	|	recording of edits that have already been applied, undo, and redo. Discards the redo branch
	|	when a new edit is recorded and limits retained history to a fixed maximum number of commands.
	|	Tracks the Scene's save-point index to determine whether the current command history matches
	|	the saved state, including when the original save point becomes unreachable.
	--------------------------------------------------------------------------------------------------*/
	class CommandHistory
	{
	private:
		std::vector<std::unique_ptr<EditorCommand>> m_commands;												// Recorded commands in execution order
		int m_index;																						// Number of applied commands and position of the next redo
		int m_savePoint;																					// History index at the last save, or -1 if unreachable

	public:
		static constexpr std::size_t kMaxCommands = 500;													// Maximum number of commands retained

		CommandHistory();																					// Constructor

		bool Execute(std::unique_ptr<EditorCommand> pCommand, CommandContext& context);						// Applies a command and records it on success
		void PushApplied(std::unique_ptr<EditorCommand> pCommand);											// Records an already applied command, discarding the redo branch
		bool Undo(CommandContext& context);																	// Reverts the most recently applied command
		bool Redo(CommandContext& context);																	// Reapplies the next command, discarding the redo branch on failure

		bool CanUndo() const noexcept;																		// Returns whether a command can be undone
		bool CanRedo() const noexcept;																		// Returns whether a command can be redone
		std::string GetUndoName() const;																	// Returns the next undo command's name, or empty
		std::string GetRedoName() const;																	// Returns the next redo command's name, or empty

		void MarkSaved() noexcept;																			// Records the current index as the save point
		bool IsAtSavePoint() const noexcept;																// Returns whether the history matches the saved state
		void Clear() noexcept;																				// Removes all commands and resets the save point
	};
}