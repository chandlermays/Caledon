/*------------------------------
| File: EditorCommands.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorCommands.h"

#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Scene/Component.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <algorithm>

namespace
{
	using namespace CaledonEngine;

	/*---------------------------------------------------------------
	| --- FindObject: Finds a live GameObject by ID, or nullptr --- |
	---------------------------------------------------------------*/
	GameObject* FindObject(const Scene& scene, std::uint64_t id)
	{
		if (id == 0)
			return nullptr;

		GameObject* pObject = scene.FindGameObject(id);
		return (pObject && !pObject->IsPendingDestroy()) ? pObject : nullptr;
	}

	/*------------------------------------------------------------------------------------
	| --- ParentOf: Resolves a parent ID, returning false if a nonzero ID is missing --- |
	------------------------------------------------------------------------------------*/
	bool ParentOf(const Scene& scene, std::uint64_t parentId, GameObject*& outParent)
	{
		outParent = FindObject(scene, parentId);
		return parentId == 0 || outParent != nullptr;
	}
}



/*-----------------------------------------
| --- ComponentRef Method Definitions --- |
-----------------------------------------*/
/*----------------------------------------------------------
| --- Of: Creates a reference to an existing Component --- |
----------------------------------------------------------*/
CaledonEditor::ComponentRef CaledonEditor::ComponentRef::Of(const Component& component)
{
	ComponentRef ref;
	ref.typeName = component.GetTypeName();

	const GameObject* pOwner = component.GetOwner();
	if (!pOwner)
		return ref;

	ref.objectId = pOwner->GetID();
	for (const auto& pOther : pOwner->GetAllComponents())
	{
		if (pOther.get() == &component)
			break;
		if (pOther && !pOther->IsPendingDestroy() && pOther->GetTypeName() == ref.typeName)
			++ref.occurrence;
	}
	return ref;
}

/*--------------------------------------------------------------------------
| --- Resolve: Finds the referenced Component in the Scene, or nullptr --- |
--------------------------------------------------------------------------*/
CaledonEngine::Component* CaledonEditor::ComponentRef::Resolve(const Scene& scene) const
{
	GameObject* pObject = FindObject(scene, objectId);
	if (!pObject)
		return nullptr;

	int seen = 0;
	for (const auto& pComponent : pObject->GetAllComponents())
	{
		if (!pComponent || pComponent->IsPendingDestroy() || pComponent->GetTypeName() != typeName)
			continue;
		if (seen++ == occurrence)
			return pComponent.get();
	}
	return nullptr;
}



/*--------------------------------------------
| --- CompoundCommand Method Definitions --- |
--------------------------------------------*/
/*-----------------------------------------------------------------------
| --- Constructor: Constructs a CompoundCommand with default values --- |
-----------------------------------------------------------------------*/
CaledonEditor::CompoundCommand::CompoundCommand(std::string name)
	: m_name{ std::move(name) }
	, m_commands{}
{ }

/*------------------------------------------------------------
| --- Add: Appends a command to the group, ignoring null --- |
------------------------------------------------------------*/
void CaledonEditor::CompoundCommand::Add(std::unique_ptr<EditorCommand> pCommand)
{
	if (pCommand)
		m_commands.push_back(std::move(pCommand));
}

/*------------------------------------------------------------
| --- IsEmpty: Returns whether the group has no commands --- |
------------------------------------------------------------*/
bool CaledonEditor::CompoundCommand::IsEmpty() const noexcept
{
	return m_commands.empty();
}

/*---------------------------------------------------
| --- GetName: Returns the group's display name --- |
---------------------------------------------------*/
std::string CaledonEditor::CompoundCommand::GetName() const
{
	return m_name;
}

/*-----------------------------------------------------------------------
| --- Apply: Applies each command in order, rolling back on failure --- |
-----------------------------------------------------------------------*/
bool CaledonEditor::CompoundCommand::Apply(CommandContext& context)
{
	for (std::size_t i = 0; i < m_commands.size(); ++i)
	{
		if (!m_commands[i]->Apply(context))
		{
			for (std::size_t j = i; j-- > 0;)
				m_commands[j]->Revert(context);
			return false;
		}
	}
	return true;
}

/*-------------------------------------------------------
| --- Revert: Reverts each command in reverse order --- |
-------------------------------------------------------*/
void CaledonEditor::CompoundCommand::Revert(CommandContext& context)
{
	for (auto it = m_commands.rbegin(); it != m_commands.rend(); ++it)
	{
		(*it)->Revert(context);
	}
}



/*--------------------------------------------
| --- PropertyCommand Method Definitions --- |
--------------------------------------------*/
/*-----------------------------------------------------------------------
| --- Constructor: Constructs a PropertyCommand with default values --- |
-----------------------------------------------------------------------*/
CaledonEditor::PropertyCommand::PropertyCommand(ComponentRef component, std::string property, PropertyValue oldValue, PropertyValue newValue)
	: m_component{ std::move(component) }
	, m_property{ std::move(property) }
	, m_oldValue{ std::move(oldValue) }
	, m_newValue{ std::move(newValue) }
{ }

/*--------------------------------------------------------------------
| --- GetName: Returns "Change" plus the property's display name --- |
--------------------------------------------------------------------*/
std::string CaledonEditor::PropertyCommand::GetName() const
{
	PropertyDescriptor display;
	display.name = m_property;
	return "Change " + display.GetDisplayName();
}

/*-----------------------------------
| --- Apply: Sets the new value --- |
-----------------------------------*/
bool CaledonEditor::PropertyCommand::Apply(CommandContext& context)
{
	return SetValue(context, m_newValue);
}

/*----------------------------------------
| --- Revert: Restores the old value --- |
----------------------------------------*/
void CaledonEditor::PropertyCommand::Revert(CommandContext& context)
{
	SetValue(context, m_oldValue);
}

/*--------------------------------------------------------------------
| --- SetValue: Writes a value through the property's descriptor --- |
--------------------------------------------------------------------*/
bool CaledonEditor::PropertyCommand::SetValue(CommandContext& context, const PropertyValue& value) const
{
	Component* pComponent = m_component.Resolve(context.scene);
	const ComponentTypeDescriptor* pDescriptor = context.registry.GetDescriptor(m_component.typeName);
	const PropertyDescriptor* pProperty = pDescriptor ? pDescriptor->FindProperty(m_property) : nullptr;
	return pComponent && pProperty && pProperty->Set(*pComponent, value);
}



/*---------------------------------------------------
| --- GameObjectFieldCommand Method Definitions --- |
---------------------------------------------------*/
/*------------------------------------------------------------------------------
| --- Constructor: Constructs a GameObjectFieldCommand with default values --- |
------------------------------------------------------------------------------*/
CaledonEditor::GameObjectFieldCommand::GameObjectFieldCommand(std::uint64_t objectId, Field field, PropertyValue oldValue, PropertyValue newValue)
	: m_objectId{ objectId }
	, m_field{ field }
	, m_oldValue{ std::move(oldValue) }
	, m_newValue{ std::move(newValue) }
{ }

/*------------------------------------------------------------
| --- GetName: Returns a name based on the changed field --- |
------------------------------------------------------------*/
std::string CaledonEditor::GameObjectFieldCommand::GetName() const
{
	switch (m_field)
	{
	case Field::Name:		return "Rename";
	case Field::Tag:		return "Change Tag";
	case Field::Layer:		return "Change Layer";
	case Field::Active:		return std::holds_alternative<bool>(m_newValue) && std::get<bool>(m_newValue) ? "Set Active" : "Set Inactive";
	}
	return "Change";
}

/*-----------------------------------
| --- Apply: Sets the new value --- |
-----------------------------------*/
bool CaledonEditor::GameObjectFieldCommand::Apply(CommandContext& context)
{
	return SetValue(context, m_newValue);
}

/*----------------------------------------
| --- Revert: Restores the old value --- |
----------------------------------------*/
void CaledonEditor::GameObjectFieldCommand::Revert(CommandContext& context)
{
	SetValue(context, m_oldValue);
}

/*-----------------------------------------------------------------------
| --- SetValue: Writes a value to the field after checking its type --- |
-----------------------------------------------------------------------*/
bool CaledonEditor::GameObjectFieldCommand::SetValue(CommandContext& context, const PropertyValue& value) const
{
	GameObject* pObject = FindObject(context.scene, m_objectId);
	if (!pObject)
		return false;

	switch (m_field)
	{
	case Field::Name:
		if (!std::holds_alternative<std::string>(value)) return false;
		pObject->SetName(std::get<std::string>(value));
		return true;
	case Field::Tag:
		if (!std::holds_alternative<std::string>(value)) return false;
		pObject->SetTag(std::get<std::string>(value));
		return true;
	case Field::Layer:
		if (!std::holds_alternative<int>(value)) return false;
		pObject->SetLayer(std::get<int>(value));
		return true;
	case Field::Active:
		if (!std::holds_alternative<bool>(value)) return false;
		pObject->SetActive(std::get<bool>(value));
		return true;
	}
	return false;
}



/*---------------------------------------------------
| --- ComponentActiveCommand Method Definitions --- |
---------------------------------------------------*/
/*------------------------------------------------------------------------------
| --- Constructor: Constructs a ComponentActiveCommand with default values --- |
------------------------------------------------------------------------------*/
CaledonEditor::ComponentActiveCommand::ComponentActiveCommand(ComponentRef component, bool isActive)
	: m_component{ std::move(component) }
	, m_isActive{ isActive }
{ }

/*-------------------------------------------------------------------
| --- GetName: Returns "Enable" or "Disable" plus the type name --- |
-------------------------------------------------------------------*/
std::string CaledonEditor::ComponentActiveCommand::GetName() const
{
	return (m_isActive ? "Enable " : "Disable ") + m_component.typeName;
}

/*--------------------------------------------------
| --- Apply: Sets the Component's active state --- |
--------------------------------------------------*/
bool CaledonEditor::ComponentActiveCommand::Apply(CommandContext& context)
{
	Component* pComponent = m_component.Resolve(context.scene);
	if (!pComponent)
		return false;

	pComponent->SetActive(m_isActive);
	return true;
}

/*------------------------------------------------
| --- Revert: Sets the opposite active state --- |
------------------------------------------------*/
void CaledonEditor::ComponentActiveCommand::Revert(CommandContext& context)
{
	if (Component* pComponent = m_component.Resolve(context.scene))
		pComponent->SetActive(!m_isActive);
}



/*-------------------------------------------------
| --- CreateObjectsCommand Method Definitions --- |
-------------------------------------------------*/
/*----------------------------------------------------------------------------
| --- Constructor: Constructs a CreateObjectsCommand with default values --- |
----------------------------------------------------------------------------*/
CaledonEditor::CreateObjectsCommand::CreateObjectsCommand(std::string name, std::string snapshot, std::uint64_t parentId, int siblingIndex, bool useFreshIds)
	: m_name{ std::move(name) }
	, m_snapshot{ std::move(snapshot) }
	, m_parentId{ parentId }
	, m_siblingIndex{ siblingIndex }
	, m_useFreshIds{ useFreshIds }
	, m_createdIds{}
{ }

/*------------------------------------------------------------------------
| --- GetCreatedIDs: Returns the IDs of the created root GameObjects --- |
------------------------------------------------------------------------*/
const std::vector<std::uint64_t>& CaledonEditor::CreateObjectsCommand::GetCreatedIDs() const noexcept
{
	return m_createdIds;
}

/*-------------------------------------------------------
| --- GetName: Returns the operation's display name --- |
-------------------------------------------------------*/
std::string CaledonEditor::CreateObjectsCommand::GetName() const
{
	return m_name;
}

/*----------------------------------------------------------
| --- Apply: Creates the GameObjects from the snapshot --- |
----------------------------------------------------------*/
bool CaledonEditor::CreateObjectsCommand::Apply(CommandContext& context)
{
	GameObject* pParent = nullptr;
	if (!ParentOf(context.scene, m_parentId, pParent))
		return false;

	SceneSerializer serializer{ context.registry, context.pLogging };
	const std::vector<GameObject*> created = serializer.LoadGameObjectsFromString(m_snapshot, context.scene, pParent, m_siblingIndex, !m_useFreshIds);
	if (created.empty())
		return false;

	m_createdIds.clear();
	for (const GameObject* pObject : created)
	{
		m_createdIds.push_back(pObject->GetID());
	}

	if (m_useFreshIds)
	{
		const std::vector<const GameObject*> roots{ created.begin(), created.end() };
		serializer.SaveGameObjectsToString(roots, m_snapshot);
		m_useFreshIds = false;
	}
	return true;
}

/*--------------------------------------------------
| --- Revert: Destroys the created GameObjects --- |
--------------------------------------------------*/
void CaledonEditor::CreateObjectsCommand::Revert(CommandContext& context)
{
	for (std::uint64_t id : m_createdIds)
	{
		if (GameObject* pObject = FindObject(context.scene, id))
			pObject->Destroy();
	}
	context.scene.FlushPendingChanges();
}



/*-------------------------------------------------
| --- DeleteObjectsCommand Method Definitions --- |
-------------------------------------------------*/
/*----------------------------------------------------------------------------
| --- Constructor: Constructs a DeleteObjectsCommand with default values --- |
----------------------------------------------------------------------------*/
CaledonEditor::DeleteObjectsCommand::DeleteObjectsCommand(std::vector<std::uint64_t> ids)
	: m_ids{ std::move(ids) }
	, m_entries{}
{ }

/*-----------------------------------
| --- GetName: Returns "Delete" --- |
-----------------------------------*/
std::string CaledonEditor::DeleteObjectsCommand::GetName() const
{
	return "Delete";
}

/*-------------------------------------------------------
| --- Apply: Snapshots and destroys the GameObjects --- |
-------------------------------------------------------*/
bool CaledonEditor::DeleteObjectsCommand::Apply(CommandContext& context)
{
	SceneSerializer serializer{ context.registry, context.pLogging };

	m_entries.clear();
	for (std::uint64_t id : m_ids)
	{
		GameObject* pObject = FindObject(context.scene, id);
		if (!pObject)
			continue;

		Entry entry;
		entry.id = id;
		entry.parentId = pObject->GetParent() ? pObject->GetParent()->GetID() : 0;
		entry.siblingIndex = pObject->GetSiblingIndex();
		serializer.SaveGameObjectsToString({ pObject }, entry.snapshot);
		m_entries.push_back(std::move(entry));
	}

	if (m_entries.empty())
		return false;

	for (const Entry& entry : m_entries)
	{
		if (GameObject* pObject = FindObject(context.scene, entry.id))
			pObject->Destroy();
	}
	context.scene.FlushPendingChanges();
	return true;
}

/*---------------------------------------------------------------
| --- Revert: Restores the GameObjects from their snapshots --- |
---------------------------------------------------------------*/
void CaledonEditor::DeleteObjectsCommand::Revert(CommandContext& context)
{
	std::vector<const Entry*> order;
	for (const Entry& entry : m_entries)
	{
		order.push_back(&entry);
	}
	std::stable_sort(order.begin(), order.end(), [](const Entry* a, const Entry* b) { return a->siblingIndex < b->siblingIndex; });

	SceneSerializer serializer{ context.registry, context.pLogging };
	for (const Entry* pEntry : order)
	{
		GameObject* pParent = nullptr;
		if (!ParentOf(context.scene, pEntry->parentId, pParent))
			pParent = nullptr;

		serializer.LoadGameObjectsFromString(pEntry->snapshot, context.scene, pParent, pEntry->siblingIndex, true);
	}
}



/*--------------------------------------------
| --- ReparentCommand Method Definitions --- |
--------------------------------------------*/
/*-----------------------------------------------------------------------
| --- Constructor: Constructs a ReparentCommand with default values --- |
-----------------------------------------------------------------------*/
CaledonEditor::ReparentCommand::ReparentCommand(std::uint64_t objectId, std::uint64_t newParentId, int newIndex)
	: m_objectId{ objectId }
	, m_newParentId{ newParentId }
	, m_newIndex{ newIndex }
	, m_oldParentId{ 0 }
	, m_oldIndex{ -1 }
	, m_oldPose{}
	, m_newPose{}
	, m_hasApplied{ false }
{ }

/*---------------------------------
| --- GetName: Returns "Move" --- |
---------------------------------*/
std::string CaledonEditor::ReparentCommand::GetName() const
{
	return "Move";
}

/*-----------------------------------------------------------------
| --- Apply: Moves the GameObject to its new parent and index --- |
-----------------------------------------------------------------*/
bool CaledonEditor::ReparentCommand::Apply(CommandContext& context)
{
	GameObject* pObject = FindObject(context.scene, m_objectId);
	if (!pObject)
		return false;

	if (!m_hasApplied)
	{
		const Transform& transform = pObject->GetTransform();
		m_oldParentId = pObject->GetParent() ? pObject->GetParent()->GetID() : 0;
		m_oldIndex = pObject->GetSiblingIndex();
		m_oldPose = LocalPose{ transform.GetLocalPosition(), transform.GetLocalRotation(), transform.GetLocalScale() };

		if (!Move(context, *pObject, m_newParentId, m_newIndex, nullptr))
			return false;

		m_newPose = LocalPose{ transform.GetLocalPosition(), transform.GetLocalRotation(), transform.GetLocalScale() };
		m_hasApplied = true;
		return true;
	}

	return Move(context, *pObject, m_newParentId, m_newIndex, &m_newPose);
}

/*-----------------------------------------------------------------
| --- Revert: Moves the GameObject back and restores its pose --- |
-----------------------------------------------------------------*/
void CaledonEditor::ReparentCommand::Revert(CommandContext& context)
{
	if (GameObject* pObject = FindObject(context.scene, m_objectId))
		Move(context, *pObject, m_oldParentId, m_oldIndex, &m_oldPose);
}

/*-----------------------------------------------------------------------------------------
| --- Move: Reparents the GameObject, keeping its world pose or applying a local pose --- |
-----------------------------------------------------------------------------------------*/
bool CaledonEditor::ReparentCommand::Move(CommandContext& context, GameObject& gameObject, std::uint64_t parentId, int index, const LocalPose* pPose)
{
	GameObject* pParent = nullptr;
	if (!ParentOf(context.scene, parentId, pParent))
		return false;

	if (!gameObject.SetParent(pParent, pPose == nullptr, index))
		return false;

	if (pPose)
	{
		Transform& transform = gameObject.GetTransform();
		transform.SetLocalPosition(pPose->position);
		transform.SetLocalRotation(pPose->rotation);
		transform.SetLocalScale(pPose->scale);
	}
	return true;
}



/*------------------------------------------------
| --- AddComponentCommand Method Definitions --- |
------------------------------------------------*/
/*----------------------------------------------------------------------------
| --- Constructor: Constructs an AddComponentCommand with default values --- |
----------------------------------------------------------------------------*/
CaledonEditor::AddComponentCommand::AddComponentCommand(std::uint64_t objectId, std::string typeName)
	: m_objectId{ objectId }
	, m_typeName{ std::move(typeName) }
	, m_added{}
{ }

/*---------------------------------------------------
| --- GetName: Returns "Add" plus the type name --- |
---------------------------------------------------*/
std::string CaledonEditor::AddComponentCommand::GetName() const
{
	return "Add " + m_typeName;
}

/*------------------------------------------------------------------------
| --- Apply: Creates the Component and attaches it to the GameObject --- |
------------------------------------------------------------------------*/
bool CaledonEditor::AddComponentCommand::Apply(CommandContext& context)
{
	GameObject* pObject = FindObject(context.scene, m_objectId);
	std::unique_ptr<Component> pComponent = pObject ? context.registry.Create(m_typeName) : nullptr;
	if (!pComponent)
		return false;

	Component* pRaw = pComponent.get();
	pObject->AddComponent(std::move(pComponent));
	m_added = ComponentRef::Of(*pRaw);
	return true;
}

/*---------------------------------------------
| --- Revert: Removes the added Component --- |
---------------------------------------------*/
void CaledonEditor::AddComponentCommand::Revert(CommandContext& context)
{
	Component* pComponent = m_added.Resolve(context.scene);
	if (pComponent && pComponent->GetOwner())
	{
		pComponent->GetOwner()->RemoveComponent(pComponent);
		context.scene.FlushPendingChanges();
	}
}



/*---------------------------------------------------
| --- RemoveComponentCommand Method Definitions --- |
---------------------------------------------------*/
/*------------------------------------------------------------------------------
| --- Constructor: Constructs a RemoveComponentCommand with default values --- |
------------------------------------------------------------------------------*/
CaledonEditor::RemoveComponentCommand::RemoveComponentCommand(ComponentRef component)
	: m_component{ std::move(component) }
	, m_snapshot{}
	, m_listIndex{ -1 }
{ }

/*------------------------------------------------------
| --- GetName: Returns "Remove" plus the type name --- |
------------------------------------------------------*/
std::string CaledonEditor::RemoveComponentCommand::GetName() const
{
	return "Remove " + m_component.typeName;
}

/*----------------------------------------------------------------------------
| --- Apply: Snapshots and removes the Component, refusing the Transform --- |
----------------------------------------------------------------------------*/
bool CaledonEditor::RemoveComponentCommand::Apply(CommandContext& context)
{
	Component* pComponent = m_component.Resolve(context.scene);
	GameObject* pOwner = pComponent ? pComponent->GetOwner() : nullptr;
	if (!pOwner || pComponent == &pOwner->GetTransform())
		return false;

	SceneSerializer serializer{ context.registry, context.pLogging };
	if (!serializer.SaveComponentToString(*pComponent, m_snapshot))
		return false;

	m_listIndex = 0;
	for (const auto& pOther : pOwner->GetAllComponents())
	{
		if (pOther.get() == pComponent)
			break;
		if (pOther && !pOther->IsPendingDestroy())
			++m_listIndex;
	}

	pOwner->RemoveComponent(pComponent);
	context.scene.FlushPendingChanges();
	return true;
}

/*-----------------------------------------------------------------
| --- Revert: Restores the Component at its original position --- |
-----------------------------------------------------------------*/
void CaledonEditor::RemoveComponentCommand::Revert(CommandContext& context)
{
	if (GameObject* pObject = FindObject(context.scene, m_component.objectId))
	{
		SceneSerializer serializer{ context.registry, context.pLogging };
		serializer.LoadComponentFromString(m_snapshot, *pObject, m_listIndex);
	}
}



/*-------------------------------------------
| --- CommandHistory Method Definitions --- |
-------------------------------------------*/
/*----------------------------------------------------------------------
| --- Constructor: Constructs a CommandHistory with default values --- |
----------------------------------------------------------------------*/
CaledonEditor::CommandHistory::CommandHistory()
	: m_commands{}
	, m_index{ 0 }
	, m_savePoint{ 0 }
{ }

/*--------------------------------------------------------------
| --- Execute: Applies a command and records it on success --- |
--------------------------------------------------------------*/
bool CaledonEditor::CommandHistory::Execute(std::unique_ptr<EditorCommand> pCommand, CommandContext& context)
{
	if (!pCommand || !pCommand->Apply(context))
		return false;

	PushApplied(std::move(pCommand));
	return true;
}

/*-------------------------------------------------------------------------------------
| --- PushApplied: Records an already applied command, discarding the redo branch --- |
-------------------------------------------------------------------------------------*/
void CaledonEditor::CommandHistory::PushApplied(std::unique_ptr<EditorCommand> pCommand)
{
	if (!pCommand)
		return;

	m_commands.erase(m_commands.begin() + m_index, m_commands.end());
	if (m_savePoint > m_index)
		m_savePoint = -1;

	m_commands.push_back(std::move(pCommand));
	++m_index;

	if (m_commands.size() > kMaxCommands)
	{
		m_commands.erase(m_commands.begin());
		--m_index;
		m_savePoint = (m_savePoint > 0) ? m_savePoint - 1 : -1;
	}
}

/*---------------------------------------------------------
| --- Undo: Reverts the most recently applied command --- |
---------------------------------------------------------*/
bool CaledonEditor::CommandHistory::Undo(CommandContext& context)
{
	if (!CanUndo())
		return false;

	--m_index;
	m_commands[static_cast<std::size_t>(m_index)]->Revert(context);
	return true;
}

/*---------------------------------------------------------------------------------
| --- Redo: Reapplies the next command, discarding the redo branch on failure --- |
---------------------------------------------------------------------------------*/
bool CaledonEditor::CommandHistory::Redo(CommandContext& context)
{
	if (!CanRedo())
		return false;

	if (!m_commands[static_cast<std::size_t>(m_index)]->Apply(context))
	{
		m_commands.erase(m_commands.begin() + m_index, m_commands.end());
		if (m_savePoint > m_index)
			m_savePoint = -1;
		return false;
	}
	++m_index;
	return true;
}

/*----------------------------------------------------------
| --- CanUndo: Returns whether a command can be undone --- |
----------------------------------------------------------*/
bool CaledonEditor::CommandHistory::CanUndo() const noexcept
{
	return m_index > 0;
}

/*----------------------------------------------------------
| --- CanRedo: Returns whether a command can be redone --- |
----------------------------------------------------------*/
bool CaledonEditor::CommandHistory::CanRedo() const noexcept
{
	return m_index < static_cast<int>(m_commands.size());
}

/*---------------------------------------------------------------------
| --- GetUndoName: Returns the next undo command's name, or empty --- |
---------------------------------------------------------------------*/
std::string CaledonEditor::CommandHistory::GetUndoName() const
{
	return CanUndo() ? m_commands[static_cast<std::size_t>(m_index - 1)]->GetName() : std::string{};
}

/*---------------------------------------------------------------------
| --- GetRedoName: Returns the next redo command's name, or empty --- |
---------------------------------------------------------------------*/
std::string CaledonEditor::CommandHistory::GetRedoName() const
{
	return CanRedo() ? m_commands[static_cast<std::size_t>(m_index)]->GetName() : std::string{};
}

/*----------------------------------------------------------------
| --- MarkSaved: Records the current index as the save point --- |
----------------------------------------------------------------*/
void CaledonEditor::CommandHistory::MarkSaved() noexcept
{
	m_savePoint = m_index;
}

/*----------------------------------------------------------------------------
| --- IsAtSavePoint: Returns whether the history matches the saved state --- |
----------------------------------------------------------------------------*/
bool CaledonEditor::CommandHistory::IsAtSavePoint() const noexcept
{
	return m_index == m_savePoint;
}

/*---------------------------------------------------------------
| --- Clear: Removes all commands and resets the save point --- |
---------------------------------------------------------------*/
void CaledonEditor::CommandHistory::Clear() noexcept
{
	m_commands.clear();
	m_index = 0;
	m_savePoint = 0;
}