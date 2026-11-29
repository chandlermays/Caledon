/*------------------------------
| File: HierarchyPanel.cpp
| Author: Chandler Mays
------------------------------*/
#include "HierarchyPanel.h"

#include "Editor/EditorCommands.h"
#include "Editor/EditorSelection.h"
#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"

#include <ImGUI/imgui.h>

#include <algorithm>
#include <cstring>
#include <string>

namespace
{
	using CaledonEngine::GameObject;

	/*----------------------------------------------------------------------------------
	| --- ApplyInto: Applies one part of a step and adds it to the step's compound --- |
	----------------------------------------------------------------------------------*/
	bool ApplyInto(CaledonEditor::CompoundCommand& compound, std::unique_ptr<CaledonEditor::EditorCommand> pCommand, CaledonEditor::CommandContext& context)
	{
		if (!pCommand->Apply(context))
			return false;

		compound.Add(std::move(pCommand));
		return true;
	}

	/*-----------------------------------------------------------------------
	| --- ParentIdOf: Returns a GameObject's parent's ID (0 for a root) --- |
	-----------------------------------------------------------------------*/
	std::uint64_t ParentIdOf(const GameObject& gameObject)
	{
		return gameObject.GetParent() ? gameObject.GetParent()->GetID() : 0;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*--------------------------------------------------------------
| --- Constructor: Constructs the panel for the open scene --- |
--------------------------------------------------------------*/
CaledonEditor::HierarchyPanel::HierarchyPanel(SceneDocument& document, EditorSelection& selection)
	: m_document{ document }
	, m_selection{ selection }
	, m_expanded{}
	, m_visibleRows{}
	, m_previousRows{}
	, m_pendingSingleSelect{ 0 }
	, m_renaming{ 0 }
	, m_renameBuffer{}
	, m_shouldFocusRename{ false }
	, m_pendingAction{}
{
}

/*----------------------------------------------------------------------------------------------
| --- Draw: Draws the tree. Edits picked while drawing run afterwards, so the hierarchy is --- |
| ---       never changed while it is being walked                                         --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::Draw(bool* pIsOpen)
{
	if (!ImGui::Begin(kWindowName, pIsOpen))
	{
		ImGui::End();
		return;
	}

	CaledonEngine::Scene* pScene = m_document.GetScene();
	m_selection.Prune(pScene);
	if (!pScene)
	{
		ImGui::TextDisabled("No scene is open.");
		ImGui::End();
		return;
	}

	ImGui::TextDisabled("%s%s", m_document.GetDisplayName().c_str(), m_document.IsDirty() ? "*" : "");
	ImGui::Separator();

	ImGui::BeginChild("##Tree");
	m_previousRows = std::move(m_visibleRows);
	m_visibleRows.clear();
	for (const auto& pRoot : pScene->GetGameObjects())
	{
		if (pRoot && !pRoot->IsPendingDestroy())
			DrawNode(*pRoot);
	}

	// The empty space under the rows: clicking it clears the selection, dropping there moves to the end of the roots
	const ImVec2 space{ std::max(ImGui::GetContentRegionAvail().x, 1.0f), std::max(ImGui::GetContentRegionAvail().y, ImGui::GetFrameHeight()) };
	ImGui::InvisibleButton("##EmptySpace", space);
	if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
	{
		m_selection.Clear();
	}
	if (ImGui::BeginDragDropTarget())
	{
		if (const ImGuiPayload* pPayload = ImGui::AcceptDragDropPayload(kDragPayload))
		{
			const auto* pIds = static_cast<const std::uint64_t*>(pPayload->Data);
			const std::vector<std::uint64_t> ids{ pIds, pIds + pPayload->DataSize / static_cast<int>(sizeof(std::uint64_t)) };
			m_pendingAction = [this, ids] { DropOnto(ids, nullptr, DropZone::After); };
		}
		ImGui::EndDragDropTarget();
	}
	if (ImGui::BeginPopupContextItem("##EmptyMenu"))
	{
		DrawContextMenu(nullptr);
		ImGui::EndPopup();
	}
	ImGui::EndChild();

	// A click on an already-selected row (in a multi-selection) only narrows the selection when the mouse comes up
	// without a drag, so the whole selection can be dragged
	if (m_pendingSingleSelect != 0 && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
	{
		if (ImGui::GetDragDropPayload() == nullptr)
			m_selection.Select(m_pendingSingleSelect);
		m_pendingSingleSelect = 0;
	}

	HandleShortcuts();
	ImGui::End();

	if (m_pendingAction)
	{
		std::function<void()> action = std::move(m_pendingAction);
		m_pendingAction = nullptr;
		action();
	}
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*--------------------------------------------------------------------------------------------
| --- DrawNode: Draws a GameObject's row (greyed when it, or a parent, is inactive) and, --- |
| ---           if it is open, its children                                              --- |
--------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::DrawNode(GameObject& gameObject)
{
	const std::uint64_t id = gameObject.GetID();
	const bool hasChildren = std::any_of(gameObject.GetChildren().begin(), gameObject.GetChildren().end(),
		[](const std::unique_ptr<GameObject>& pChild) { return pChild && !pChild->IsPendingDestroy(); });

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap;
	if (!hasChildren)
		flags |= ImGuiTreeNodeFlags_Leaf;
	if (m_selection.Contains(id))
		flags |= ImGuiTreeNodeFlags_Selected;

	ImGui::PushID(static_cast<int>(id ^ (id >> 32)));
	m_visibleRows.push_back(id);

	const bool isGreyed = !gameObject.IsActiveInHierarchy();
	if (isGreyed)
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));

	ImGui::SetNextItemOpen(m_expanded.count(id) > 0, ImGuiCond_Always);
	const bool isRenaming = (m_renaming == id);
	const bool isOpen = ImGui::TreeNodeEx("##Node", flags, "%s", isRenaming ? "" : gameObject.GetName().c_str());

	if (isGreyed)
		ImGui::PopStyleColor();

	if (ImGui::IsItemToggledOpen())
	{
		if (isOpen)
			m_expanded.insert(id);
		else
			m_expanded.erase(id);
	}

	HandleRowInput(gameObject);

	if (ImGui::BeginPopupContextItem("##RowMenu"))
	{
		if (!m_selection.Contains(id))
			m_selection.Select(id);				// Right-clicking an unselected row acts on that row
		DrawContextMenu(&gameObject);
		ImGui::EndPopup();
	}

	if (isRenaming)
	{
		ImGui::SameLine();
		DrawRenameField();
	}

	if (isOpen)
	{
		for (const auto& pChild : gameObject.GetChildren())
		{
			if (pChild && !pChild->IsPendingDestroy())
				DrawNode(*pChild);
		}
		ImGui::TreePop();
	}
	ImGui::PopID();
}

/*-------------------------------------------------------------------------------------------------
| --- DrawRenameField: Draws the rename field. Enter or clicking away renames; Escape cancels --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::DrawRenameField()
{
	if (m_shouldFocusRename)
	{
		ImGui::SetKeyboardFocusHere();
		m_shouldFocusRename = false;
	}

	ImGui::SetNextItemWidth(-1.0f);
	if (ImGui::InputText("##Rename", m_renameBuffer, kNameCapacity, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
	{
		m_pendingAction = [this] { CommitRename(); };
	}
	else if (ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
	{
		m_renaming = 0;
	}
	else if (ImGui::IsItemDeactivated())
	{
		m_pendingAction = [this] { CommitRename(); };
	}
}

/*---------------------------------------------------------------------------------------------
| --- DrawContextMenu: Draws the right-click menu for a row (or the empty space: nullptr) --- |
---------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::DrawContextMenu(GameObject* pTarget)
{
	const std::uint64_t targetId = pTarget ? pTarget->GetID() : 0;

	if (ImGui::MenuItem("Create Empty"))
	{
		m_pendingAction = [this] { CreateEmpty(nullptr); };
	}
	if (pTarget && ImGui::MenuItem("Create Empty Child"))
	{
		m_pendingAction = [this, targetId] { CreateEmpty(m_document.GetScene()->FindGameObject(targetId)); };
	}

	if (!pTarget)
		return;

	ImGui::Separator();
	if (ImGui::MenuItem("Rename", "F2"))
	{
		m_pendingAction = [this, targetId] { StartRename(targetId); };
	}
	if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
	{
		m_pendingAction = [this] { DuplicateSelection(); };
	}
	if (ImGui::MenuItem("Delete", "Del"))
	{
		m_pendingAction = [this] { DeleteSelection(); };
	}

	ImGui::Separator();
	const bool isActive = pTarget->IsActive();
	if (ImGui::MenuItem(isActive ? "Set Inactive" : "Set Active"))
	{
		m_pendingAction = [this, isActive] { SetSelectionActive(!isActive); };
	}
}

/*-----------------------------------------------------------------------------------------------------
| --- HandleRowInput: Selection (click, Ctrl+click, Shift+click over last frame's rows), dragging --- |
| ---                 (the top-most selected objects, or just this row) and dropping, where the   --- |
| ---                 top and bottom quarters of a row reorder and the middle reparents           --- |
-----------------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::HandleRowInput(GameObject& gameObject)
{
	const std::uint64_t id = gameObject.GetID();
	const ImGuiIO& io = ImGui::GetIO();

	if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen())
	{
		if (io.KeyShift && m_selection.GetAnchor() != 0)
		{
			// Rows below this one aren't drawn yet this frame, so the range uses every row drawn last frame
			const std::vector<std::uint64_t>& rows = m_previousRows;
			auto anchor = std::find(rows.begin(), rows.end(), m_selection.GetAnchor());
			auto clicked = std::find(rows.begin(), rows.end(), id);
			if (anchor != rows.end() && clicked != rows.end())
			{
				if (anchor > clicked)
					std::swap(anchor, clicked);
				m_selection.SetRange(std::vector<std::uint64_t>{ anchor, clicked + 1 });
			}
			else
			{
				m_selection.Select(id);
			}
		}
		else if (io.KeyCtrl)
		{
			m_selection.Toggle(id);
		}
		else if (m_selection.Contains(id) && m_selection.GetIDs().size() > 1)
		{
			m_pendingSingleSelect = id;
		}
		else
		{
			m_selection.Select(id);
		}
	}

	if (ImGui::BeginDragDropSource())
	{
		const std::vector<std::uint64_t> ids = GetDraggedIds(id);
		ImGui::SetDragDropPayload(kDragPayload, ids.data(), ids.size() * sizeof(std::uint64_t));
		if (ids.size() == 1)
			ImGui::TextUnformatted(gameObject.GetName().c_str());
		else
			ImGui::Text("%d objects", static_cast<int>(ids.size()));
		ImGui::EndDragDropSource();
		m_pendingSingleSelect = 0;
	}

	if (ImGui::BeginDragDropTarget())
	{
		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();
		const float position = (ImGui::GetMousePos().y - min.y) / std::max(max.y - min.y, 1.0f);
		const DropZone zone = (position < 0.25f) ? DropZone::Before : (position > 0.75f) ? DropZone::After : DropZone::Into;

		if (const ImGuiPayload* pPayload = ImGui::AcceptDragDropPayload(kDragPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect))
		{
			// Show where it will go: a line between rows, or a box around the new parent
			ImDrawList* pDrawList = ImGui::GetWindowDrawList();
			const ImU32 color = ImGui::GetColorU32(ImGuiCol_DragDropTarget);
			if (zone == DropZone::Into)
				pDrawList->AddRect(min, max, color, 0.0f, 0, 2.0f);
			else
				pDrawList->AddLine(ImVec2(min.x, zone == DropZone::Before ? min.y : max.y), ImVec2(max.x, zone == DropZone::Before ? min.y : max.y), color, 2.0f);

			if (pPayload->IsDelivery())
			{
				const auto* pIds = static_cast<const std::uint64_t*>(pPayload->Data);
				const std::vector<std::uint64_t> ids{ pIds, pIds + pPayload->DataSize / static_cast<int>(sizeof(std::uint64_t)) };
				m_pendingAction = [this, ids, id, zone] { DropOnto(ids, m_document.GetScene()->FindGameObject(id), zone); };
			}
		}
		ImGui::EndDragDropTarget();
	}
}

/*---------------------------------------------------------------------------------------------
| --- HandleShortcuts: While the panel has focus and no text field is active: F2 renames, --- |
| ---                  Delete deletes and Ctrl+D duplicates the selection                 --- |
---------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::HandleShortcuts()
{
	if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::IsAnyItemActive() || m_renaming != 0 || m_pendingAction || m_selection.IsEmpty())
		return;

	if (ImGui::IsKeyPressed(ImGuiKey_F2, false))
	{
		const std::uint64_t id = m_selection.GetPrimary();
		m_pendingAction = [this, id] { StartRename(id); };
	}
	else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false))
	{
		m_pendingAction = [this] { DeleteSelection(); };
	}
	else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
	{
		m_pendingAction = [this] { DuplicateSelection(); };
	}
}

/*--------------------------------------------------------------------------------------------------
| --- GetDraggedIds: Dragging a selected row moves the top-most selected objects (in Hierarchy --- |
| ---                order); dragging an unselected row moves just that row                    --- |
--------------------------------------------------------------------------------------------------*/
std::vector<std::uint64_t> CaledonEditor::HierarchyPanel::GetDraggedIds(std::uint64_t pressedId) const
{
	if (!m_selection.Contains(pressedId) || !m_document.GetScene())
		return { pressedId };

	std::vector<std::uint64_t> ids;
	for (const GameObject* pObject : m_selection.GetTopMost(*m_document.GetScene()))
	{
		ids.push_back(pObject->GetID());
	}
	return ids;
}

/*----------------------------------------------------------------------------------------------------
| --- DropOnto: Moves the dragged objects, as one undoable step. Into: each becomes the target's --- |
| ---           last child. Before/After: the first goes next to the target and each next one    --- |
| ---           right after the one before it, so they keep their order. Each index is worked    --- |
| ---           out just before its move (an earlier move can shift it); an object can't go      --- |
| ---           inside itself. No target = the end of the scene's roots                          --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::DropOnto(const std::vector<std::uint64_t>& ids, GameObject* pTarget, DropZone zone)
{
	CaledonEngine::Scene* pScene = m_document.GetScene();
	if (!pScene)
		return;

	CommandContext context = m_document.MakeContext();
	auto pCompound = std::make_unique<CompoundCommand>("Move");

	GameObject* pAnchor = pTarget;			// Before/After: what the next object is placed next to
	DropZone anchorZone = zone;

	for (std::uint64_t id : ids)
	{
		GameObject* pObject = pScene->FindGameObject(id);
		if (!pObject || pObject->IsPendingDestroy() || pObject == pTarget)
			continue;

		std::uint64_t parentId = 0;
		int index = -1;
		if (pTarget == nullptr)
		{
			parentId = 0;
		}
		else if (zone == DropZone::Into)
		{
			parentId = pTarget->GetID();
		}
		else
		{
			// Same parent: taking the object out first shifts the ones after it, so the place is worked out from the result
			GameObject* pParent = pAnchor->GetParent();
			parentId = pParent ? pParent->GetID() : 0;
			const int anchorIndex = pAnchor->GetSiblingIndex();
			const bool isSameParent = (pObject->GetParent() == pParent);
			const int currentIndex = pObject->GetSiblingIndex();

			index = (anchorZone == DropZone::Before) ? anchorIndex : anchorIndex + 1;
			if (isSameParent && currentIndex < anchorIndex)
				--index;
		}

		// An object can't go inside itself
		GameObject* pNewParent = parentId ? pScene->FindGameObject(parentId) : nullptr;
		if (pNewParent && (pNewParent == pObject || pObject->IsAncestorOf(pNewParent)))
			continue;

		if (!ApplyInto(*pCompound, std::make_unique<ReparentCommand>(id, parentId, index), context))
			continue;

		if (zone != DropZone::Into && pTarget != nullptr)
		{
			pAnchor = pObject;
			anchorZone = DropZone::After;
		}
	}

	if (!pCompound->IsEmpty())
	{
		if (zone == DropZone::Into && pTarget)
			m_expanded.insert(pTarget->GetID());
		m_document.PushApplied(std::move(pCompound));
	}
}

/*--------------------------------------------------------------
| --- StartRename: Shows the rename field for a GameObject --- |
--------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::StartRename(std::uint64_t id)
{
	const GameObject* pObject = m_document.GetScene() ? m_document.GetScene()->FindGameObject(id) : nullptr;
	if (!pObject)
		return;

	const std::string& name = pObject->GetName();
	const std::size_t length = std::min(name.size(), kNameCapacity - 1);
	std::memcpy(m_renameBuffer, name.data(), length);
	m_renameBuffer[length] = '\0';

	m_renaming = id;
	m_shouldFocusRename = true;
	m_selection.Select(id);
}

/*--------------------------------------------------------------------------
| --- CommitRename: Renames to the typed name, as one undoable command --- |
--------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::CommitRename()
{
	const std::uint64_t id = m_renaming;
	m_renaming = 0;

	const GameObject* pObject = m_document.GetScene() ? m_document.GetScene()->FindGameObject(id) : nullptr;
	const std::string name = m_renameBuffer;
	if (!pObject || name.empty() || name == pObject->GetName())
		return;

	m_document.Execute(std::make_unique<GameObjectFieldCommand>(id, GameObjectFieldCommand::Field::Name, CaledonEngine::PropertyValue{ pObject->GetName() }, CaledonEngine::PropertyValue{ name }));
}

/*---------------------------------------------------------------------------------------------------
| --- CreateEmpty: Makes an empty GameObject (a root, or the last child of pParent) and selects --- |
| ---              it. It is built from a snapshot, so redo brings back the same ID             --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::CreateEmpty(GameObject* pParent)
{
	GameObject gameObject;
	gameObject.SetName("GameObject");

	std::string snapshot;
	CaledonEngine::SceneSerializer serializer{ m_document.GetRegistry() };
	serializer.SaveGameObjectsToString({ &gameObject }, snapshot);

	auto pCommand = std::make_unique<CreateObjectsCommand>(pParent ? "Create Empty Child" : "Create Empty", std::move(snapshot), pParent ? pParent->GetID() : 0, -1, false);
	CreateObjectsCommand* pRaw = pCommand.get();
	const std::vector<std::uint64_t>* pCreated = &pRaw->GetCreatedIds();
	if (m_document.Execute(std::move(pCommand)))
	{
		m_selection.Set(*pCreated);
		if (pParent)
			m_expanded.insert(pParent->GetID());
	}
}

/*---------------------------------------------------------------------------------------------------
| --- DuplicateSelection: Copies the top-most selected objects with fresh IDs, each right after --- |
| ---                     its original, as one undoable step, and selects the copies            --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::DuplicateSelection()
{
	CaledonEngine::Scene* pScene = m_document.GetScene();
	if (!pScene)
		return;

	CommandContext context = m_document.MakeContext();
	CaledonEngine::SceneSerializer serializer{ m_document.GetRegistry() };
	auto pCompound = std::make_unique<CompoundCommand>("Duplicate");
	std::vector<std::uint64_t> copies;

	for (const std::uint64_t id : [&] { std::vector<std::uint64_t> ids; for (const GameObject* p : m_selection.GetTopMost(*pScene)) ids.push_back(p->GetID()); return ids; }())
	{
		const GameObject* pOriginal = pScene->FindGameObject(id);
		if (!pOriginal)
			continue;

		std::string snapshot;
		serializer.SaveGameObjectsToString({ pOriginal }, snapshot);

		auto pCommand = std::make_unique<CreateObjectsCommand>("Duplicate", std::move(snapshot), ParentIdOf(*pOriginal), pOriginal->GetSiblingIndex() + 1, true);
		CreateObjectsCommand* pRaw = pCommand.get();
		if (ApplyInto(*pCompound, std::move(pCommand), context))
			copies.insert(copies.end(), pRaw->GetCreatedIds().begin(), pRaw->GetCreatedIds().end());
	}

	if (!pCompound->IsEmpty())
	{
		m_document.PushApplied(std::move(pCompound));
		m_selection.Set(copies);
	}
}

/*---------------------------------------------------------------------------
| --- DeleteSelection: Deletes the top-most selected objects (undoable) --- |
---------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::DeleteSelection()
{
	CaledonEngine::Scene* pScene = m_document.GetScene();
	if (!pScene)
		return;

	std::vector<std::uint64_t> ids;
	for (const GameObject* pObject : m_selection.GetTopMost(*pScene))
	{
		ids.push_back(pObject->GetID());
	}

	if (!ids.empty() && m_document.Execute(std::make_unique<DeleteObjectsCommand>(std::move(ids))))
	{
		m_selection.Clear();
	}
}

/*---------------------------------------------------------------------------------
| --- SetSelectionActive: Sets every selected object's active flag (one step) --- |
---------------------------------------------------------------------------------*/
void CaledonEditor::HierarchyPanel::SetSelectionActive(bool isActive)
{
	CaledonEngine::Scene* pScene = m_document.GetScene();
	if (!pScene)
		return;

	auto pCompound = std::make_unique<CompoundCommand>(isActive ? "Set Active" : "Set Inactive");
	for (const GameObject* pObject : m_selection.GetObjects(*pScene))
	{
		if (pObject->IsActive() != isActive)
			pCompound->Add(std::make_unique<GameObjectFieldCommand>(pObject->GetID(), GameObjectFieldCommand::Field::Active, CaledonEngine::PropertyValue{ !isActive }, CaledonEngine::PropertyValue{ isActive }));
	}

	if (!pCompound->IsEmpty())
		m_document.Execute(std::move(pCompound));
}
