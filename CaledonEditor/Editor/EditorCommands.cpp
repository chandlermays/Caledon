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

	/*-------------------------------------------------------------------------------
	| --- FindObject: Finds a GameObject by ID (nullptr if it is gone or going) --- |
	-------------------------------------------------------------------------------*/
	GameObject* FindObject(const Scene& scene, std::uint64_t id)
	{
		if (id == 0)
			return nullptr;

		GameObject* pObject = scene.FindGameObject(id);
		return (pObject && !pObject->IsPendingDestroy()) ? pObject : nullptr;
	}

	/*---------------------------------------------------------------------------------------------
	| --- ParentOf: Finds the parent a command should use (nullptr for the roots); false if a --- |
	| ---           parent was named but is gone                                              --- |
	---------------------------------------------------------------------------------------------*/
	bool ParentOf(const Scene& scene, std::uint64_t parentId, GameObject*& outParent)
	{
		outParent = FindObject(scene, parentId);
		return parentId == 0 || outParent != nullptr;
	}
}

/*-----------------------------------------
| --- ComponentRef Method Definitions --- |
-----------------------------------------*/
/*---------------------------------------------------------------------------------
| --- Of: Makes the reference for a Component (its owner, type and which one) --- |
---------------------------------------------------------------------------------*/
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

/*-----------------------------------------------------------------------------------
| --- Resolve: Finds the Component again (nullptr if it, or its owner, is gone) --- |
-----------------------------------------------------------------------------------*/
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
/*-------------------------------------------------------------
| --- Constructor: Constructs an empty step with its name --- |
-------------------------------------------------------------*/
CaledonEditor::CompoundCommand::CompoundCommand(std::string name)
	: m_name{ std::move(name) }
	, m_commands{}
{
}

/*-------------------------------------------------------------
| --- Add: Adds a part (applied after the ones before it) --- |
-------------------------------------------------------------*/
void CaledonEditor::CompoundCommand::Add(std::unique_ptr<EditorCommand> pCommand)
{
	if (pCommand)
		m_commands.push_back(std::move(pCommand));
}

/*--------------------------------------------
| --- IsEmpty: Checks if it has no parts --- |
--------------------------------------------*/
bool CaledonEditor::CompoundCommand::IsEmpty() const noexcept
{
	return m_commands.empty();
}

/*---------------------------------------------------
| --- GetName: Returns what the whole step does --- |
---------------------------------------------------*/
std::string CaledonEditor::CompoundCommand::GetName() const
{
	return m_name;
}

/*--------------------------------------------------------------------------------------------
| --- Apply: Applies every part in order; if one fails, the done ones are reverted, so a --- |
| ---        compound step is all or nothing                                             --- |
--------------------------------------------------------------------------------------------*/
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

/*------------------------------------------------
| --- Revert: Reverts every part, last first --- |
------------------------------------------------*/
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
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the command from the old and new values --- |
-------------------------------------------------------------------------*/
CaledonEditor::PropertyCommand::PropertyCommand(ComponentRef component, std::string property, PropertyValue oldValue, PropertyValue newValue)
	: m_component{ std::move(component) }
	, m_property{ std::move(property) }
	, m_oldValue{ std::move(oldValue) }
	, m_newValue{ std::move(newValue) }
{
}

/*----------------------------------------------
| --- GetName: Returns "Change <Property>" --- |
----------------------------------------------*/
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

/*------------------------------------
| --- Revert: Sets the old value --- |
------------------------------------*/
void CaledonEditor::PropertyCommand::Revert(CommandContext& context)
{
	SetValue(context, m_oldValue);
}

/*---------------------------------------------------------------------
| --- SetValue: Writes a value through the Component's descriptor --- |
---------------------------------------------------------------------*/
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
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the command from the old and new values --- |
-------------------------------------------------------------------------*/
CaledonEditor::GameObjectFieldCommand::GameObjectFieldCommand(std::uint64_t objectId, Field field, PropertyValue oldValue, PropertyValue newValue)
	: m_objectId{ objectId }
	, m_field{ field }
	, m_oldValue{ std::move(oldValue) }
	, m_newValue{ std::move(newValue) }
{
}

/*---------------------------------------------------------------------------------
| --- GetName: Returns "Rename", "Change Tag", "Change Layer" or "Set Active" --- |
---------------------------------------------------------------------------------*/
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

/*------------------------------------
| --- Revert: Sets the old value --- |
------------------------------------*/
void CaledonEditor::GameObjectFieldCommand::Revert(CommandContext& context)
{
	SetValue(context, m_oldValue);
}

/*-------------------------------------------------
| --- SetValue: Writes a value into the field --- |
-------------------------------------------------*/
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
/*------------------------------------------------------------------
| --- Constructor: Constructs the command for the state to set --- |
------------------------------------------------------------------*/
CaledonEditor::ComponentActiveCommand::ComponentActiveCommand(ComponentRef component, bool isActive)
	: m_component{ std::move(component) }
	, m_isActive{ isActive }
{
}

/*--------------------------------------------------------------
| --- GetName: Returns "Enable <Type>" or "Disable <Type>" --- |
--------------------------------------------------------------*/
std::string CaledonEditor::ComponentActiveCommand::GetName() const
{
	return (m_isActive ? "Enable " : "Disable ") + m_component.typeName;
}

/*-----------------------------------
| --- Apply: Sets the new state --- |
-----------------------------------*/
bool CaledonEditor::ComponentActiveCommand::Apply(CommandContext& context)
{
	Component* pComponent = m_component.Resolve(context.scene);
	if (!pComponent)
		return false;

	pComponent->SetActive(m_isActive);
	return true;
}

/*------------------------------------
| --- Revert: Sets the old state --- |
------------------------------------*/
void CaledonEditor::ComponentActiveCommand::Revert(CommandContext& context)
{
	if (Component* pComponent = m_component.Resolve(context.scene))
		pComponent->SetActive(!m_isActive);
}

/*-------------------------------------------------
| --- CreateObjectsCommand Method Definitions --- |
-------------------------------------------------*/
/*-------------------------------------------------------------------------------
| --- Constructor: Constructs the command from a snapshot and where it goes --- |
-------------------------------------------------------------------------------*/
CaledonEditor::CreateObjectsCommand::CreateObjectsCommand(std::string name, std::string snapshot, std::uint64_t parentId, int siblingIndex, bool useFreshIds)
	: m_name{ std::move(name) }
	, m_snapshot{ std::move(snapshot) }
	, m_parentId{ parentId }
	, m_siblingIndex{ siblingIndex }
	, m_useFreshIds{ useFreshIds }
	, m_createdIds{}
{
}

/*----------------------------------------------------------------
| --- GetCreatedIds: Returns the roots it made (after Apply) --- |
----------------------------------------------------------------*/
const std::vector<std::uint64_t>& CaledonEditor::CreateObjectsCommand::GetCreatedIds() const noexcept
{
	return m_createdIds;
}

/*---------------------------------------
| --- GetName: Returns what it does --- |
---------------------------------------*/
std::string CaledonEditor::CreateObjectsCommand::GetName() const
{
	return m_name;
}

/*----------------------------------------------------------------------------------------------------
| --- Apply: Builds the snapshot under its parent. With fresh IDs (the first Duplicate), the new --- |
| ---        objects are snapshotted again, so a redo after an undo brings back these same IDs   --- |
----------------------------------------------------------------------------------------------------*/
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

/*-----------------------------------------------------------------------
| --- Revert: Destroys what Apply built (at once, not at frame end) --- |
-----------------------------------------------------------------------*/
void CaledonEditor::CreateObjectsCommand::Revert(CommandContext& context)
{
	for (std::uint64_t id : m_createdIds)
	{
		if (GameObject* pObject = FindObject(context.scene, id))
			pObject->Destroy();
	}
	context.scene.FlushPendingChanges();				// The Editor runs between Scene updates, so this is safe
}

/*-------------------------------------------------
| --- DeleteObjectsCommand Method Definitions --- |
-------------------------------------------------*/
/*--------------------------------------------------------------------------------
| --- Constructor: Constructs the command for the top-most objects to delete --- |
--------------------------------------------------------------------------------*/
CaledonEditor::DeleteObjectsCommand::DeleteObjectsCommand(std::vector<std::uint64_t> ids)
	: m_ids{ std::move(ids) }
	, m_entries{}
{
}

/*-----------------------------------
| --- GetName: Returns "Delete" --- |
-----------------------------------*/
std::string CaledonEditor::DeleteObjectsCommand::GetName() const
{
	return "Delete";
}

/*--------------------------------------------------------------------------------------------------
| --- Apply: Snapshots every object first (so the sibling indices are the original ones), then --- |
| ---        destroys them and flushes at once                                                 --- |
--------------------------------------------------------------------------------------------------*/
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

/*----------------------------------------------------------------------------------------------
| --- Revert: Rebuilds each object with its own IDs in its old place, lowest sibling index --- |
| ---         first, so the later ones land where they were                                --- |
----------------------------------------------------------------------------------------------*/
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
			pParent = nullptr;					// Its parent is gone too (shouldn't happen: top-most only), so it comes back at the root

		serializer.LoadGameObjectsFromString(pEntry->snapshot, context.scene, pParent, pEntry->siblingIndex, true);
	}
}

/*--------------------------------------------
| --- ReparentCommand Method Definitions --- |
--------------------------------------------*/
/*--------------------------------------------------------------------------------
| --- Constructor: Constructs the command for a new parent and sibling index --- |
--------------------------------------------------------------------------------*/
CaledonEditor::ReparentCommand::ReparentCommand(std::uint64_t objectId, std::uint64_t newParentId, int newIndex)
	: m_objectId{ objectId }
	, m_newParentId{ newParentId }
	, m_newIndex{ newIndex }
	, m_oldParentId{ 0 }
	, m_oldIndex{ -1 }
	, m_oldPose{}
	, m_newPose{}
	, m_hasApplied{ false }
{
}

/*---------------------------------
| --- GetName: Returns "Move" --- |
---------------------------------*/
std::string CaledonEditor::ReparentCommand::GetName() const
{
	return "Move";
}

/*-------------------------------------------------------------------------------------------------
| --- Apply: The first time, the world pose is kept and the resulting local pose is recorded; --- |
| ---        a redo sets that recorded local pose directly                                    --- |
-------------------------------------------------------------------------------------------------*/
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

/*---------------------------------------------------------------------
| --- Revert: Puts it back under its old parent, in its old place --- |
---------------------------------------------------------------------*/
void CaledonEditor::ReparentCommand::Revert(CommandContext& context)
{
	if (GameObject* pObject = FindObject(context.scene, m_objectId))
		Move(context, *pObject, m_oldParentId, m_oldIndex, &m_oldPose);
}

/*-----------------------------------------------------------------------------------------------
| --- Move: Moves it under a parent at an index; with a pose, that exact local pose is set, --- |
| ---       otherwise the world pose is kept                                                --- |
-----------------------------------------------------------------------------------------------*/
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
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the command for a GameObject and a type --- |
-------------------------------------------------------------------------*/
CaledonEditor::AddComponentCommand::AddComponentCommand(std::uint64_t objectId, std::string typeName)
	: m_objectId{ objectId }
	, m_typeName{ std::move(typeName) }
	, m_added{}
{
}

/*---------------------------------------
| --- GetName: Returns "Add <Type>" --- |
---------------------------------------*/
std::string CaledonEditor::AddComponentCommand::GetName() const
{
	return "Add " + m_typeName;
}

/*----------------------------------------------------------------------------------------
| --- Apply: Adds a new Component of the type (its default values), last in the list --- |
----------------------------------------------------------------------------------------*/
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

/*-------------------------------------------------------------
| --- Revert: Removes the added Component again (at once) --- |
-------------------------------------------------------------*/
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
/*-------------------------------------------------------------
| --- Constructor: Constructs the command for a Component --- |
-------------------------------------------------------------*/
CaledonEditor::RemoveComponentCommand::RemoveComponentCommand(ComponentRef component)
	: m_component{ std::move(component) }
	, m_snapshot{}
	, m_listIndex{ -1 }
{
}

/*------------------------------------------
| --- GetName: Returns "Remove <Type>" --- |
------------------------------------------*/
std::string CaledonEditor::RemoveComponentCommand::GetName() const
{
	return "Remove " + m_component.typeName;
}

/*-------------------------------------------------------------------------------------------
| --- Apply: Snapshots the Component and its place in the list, then removes it at once --- |
-------------------------------------------------------------------------------------------*/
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

/*---------------------------------------------------------------------------
| --- Revert: Rebuilds the Component from its snapshot in its old place --- |
---------------------------------------------------------------------------*/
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
/*---------------------------------------------------------------------
| --- Constructor: Constructs an empty history (saved at index 0) --- |
---------------------------------------------------------------------*/
CaledonEditor::CommandHistory::CommandHistory()
	: m_commands{}
	, m_index{ 0 }
	, m_savePoint{ 0 }
{
}

/*------------------------------------------------------------------------------------------
| --- Execute: Applies a command and records it; a command that can't apply isn't kept --- |
------------------------------------------------------------------------------------------*/
bool CaledonEditor::CommandHistory::Execute(std::unique_ptr<EditorCommand> pCommand, CommandContext& context)
{
	if (!pCommand || !pCommand->Apply(context))
		return false;

	PushApplied(std::move(pCommand));
	return true;
}

/*---------------------------------------------------------------------------------------------------
| --- PushApplied: Records a command whose edit is already applied. Anything that could be      --- |
| ---              redone is dropped; if the save point was among it, it can't be reached again --- |
---------------------------------------------------------------------------------------------------*/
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

/*---------------------------------------------
| --- Undo: Reverts the last done command --- |
---------------------------------------------*/
bool CaledonEditor::CommandHistory::Undo(CommandContext& context)
{
	if (!CanUndo())
		return false;

	--m_index;
	m_commands[static_cast<std::size_t>(m_index)]->Revert(context);
	return true;
}

/*---------------------------------------------------------------------------------------------
| --- Redo: Re-applies the next undone command (if it can't apply any more, it is dropped --- |
| ---       with everything after it)                                                     --- |
---------------------------------------------------------------------------------------------*/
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

/*-------------------------------------------------------
| --- CanUndo: Checks if there is something to undo --- |
-------------------------------------------------------*/
bool CaledonEditor::CommandHistory::CanUndo() const noexcept
{
	return m_index > 0;
}

/*-------------------------------------------------------
| --- CanRedo: Checks if there is something to redo --- |
-------------------------------------------------------*/
bool CaledonEditor::CommandHistory::CanRedo() const noexcept
{
	return m_index < static_cast<int>(m_commands.size());
}

/*-------------------------------------------------------------------
| --- GetUndoName: Returns what Undo would undo ("" if nothing) --- |
-------------------------------------------------------------------*/
std::string CaledonEditor::CommandHistory::GetUndoName() const
{
	return CanUndo() ? m_commands[static_cast<std::size_t>(m_index - 1)]->GetName() : std::string{};
}

/*-------------------------------------------------------------------
| --- GetRedoName: Returns what Redo would redo ("" if nothing) --- |
-------------------------------------------------------------------*/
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

/*-------------------------------------------------------------------------------------
| --- IsAtSavePoint: Checks if the scene matches its file (as far as commands go) --- |
-------------------------------------------------------------------------------------*/
bool CaledonEditor::CommandHistory::IsAtSavePoint() const noexcept
{
	return m_index == m_savePoint;
}

/*----------------------------------------------------------------------
| --- Clear: Forgets every command (a scene was opened or created) --- |
----------------------------------------------------------------------*/
void CaledonEditor::CommandHistory::Clear() noexcept
{
	m_commands.clear();
	m_index = 0;
	m_savePoint = 0;
}