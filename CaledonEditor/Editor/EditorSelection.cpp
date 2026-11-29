/*------------------------------
| File: EditorSelection.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorSelection.h"

#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"

#include <algorithm>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*----------------------------------------------------
| --- Constructor: Constructs an empty selection --- |
----------------------------------------------------*/
CaledonEditor::EditorSelection::EditorSelection()
	: m_ids{}
	, m_anchor{ 0 }
{
}

/*--------------------------------
| --- Clear: Selects nothing --- |
--------------------------------*/
void CaledonEditor::EditorSelection::Clear() noexcept
{
	m_ids.clear();
	m_anchor = 0;
}

/*--------------------------------------------------------------------
| --- Select: Selects only this object (and makes it the anchor) --- |
--------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Select(std::uint64_t id)
{
	m_ids.assign(1, id);
	m_anchor = id;
}

/*--------------------------------------------------------------------------------
| --- Toggle: Adds or removes one object (Ctrl+click); it becomes the anchor --- |
--------------------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Toggle(std::uint64_t id)
{
	const auto it = std::find(m_ids.begin(), m_ids.end(), id);
	if (it != m_ids.end())
		m_ids.erase(it);
	else
		m_ids.push_back(id);
	m_anchor = id;
}

/*---------------------------------------------------------------------------
| --- SetRange: Selects exactly these, keeping the anchor (Shift+click) --- |
---------------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::SetRange(const std::vector<std::uint64_t>& ids)
{
	m_ids = ids;
}

/*-------------------------------------------------------------------
| --- Set: Selects exactly these (the first becomes the anchor) --- |
-------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Set(const std::vector<std::uint64_t>& ids)
{
	m_ids = ids;
	m_anchor = ids.empty() ? 0 : ids.front();
}

/*---------------------------------------------------
| --- Contains: Checks if an object is selected --- |
---------------------------------------------------*/
bool CaledonEditor::EditorSelection::Contains(std::uint64_t id) const noexcept
{
	return std::find(m_ids.begin(), m_ids.end(), id) != m_ids.end();
}

/*------------------------------------------------
| --- IsEmpty: Checks if nothing is selected --- |
------------------------------------------------*/
bool CaledonEditor::EditorSelection::IsEmpty() const noexcept
{
	return m_ids.empty();
}

/*-------------------------------------------------------------
| --- GetIDs: Returns the selected IDs in selection order --- |
-------------------------------------------------------------*/
const std::vector<std::uint64_t>& CaledonEditor::EditorSelection::GetIDs() const noexcept
{
	return m_ids;
}

/*----------------------------------------------------------------------
| --- GetAnchor: Returns where Shift+click ranges start (0 = none) --- |
----------------------------------------------------------------------*/
std::uint64_t CaledonEditor::EditorSelection::GetAnchor() const noexcept
{
	return m_anchor;
}

/*----------------------------------------------------------------------
| --- GetPrimary: Returns the most recently selected ID (0 = none) --- |
----------------------------------------------------------------------*/
std::uint64_t CaledonEditor::EditorSelection::GetPrimary() const noexcept
{
	return m_ids.empty() ? 0 : m_ids.back();
}

/*---------------------------------------------------------------------------------------------
| --- Prune: Drops IDs that aren't in the scene, or are waiting to be destroyed (no scene --- |
| ---        clears everything)                                                           --- |
---------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Prune(const CaledonEngine::Scene* pScene)
{
	if (!pScene)
	{
		Clear();
		return;
	}

	std::erase_if(m_ids, [pScene](std::uint64_t id)
		{
			const CaledonEngine::GameObject* pObject = pScene->FindGameObject(id);
			return pObject == nullptr || pObject->IsPendingDestroy() || !pScene->Contains(pObject);
		});

	if (m_anchor != 0 && !Contains(m_anchor))
	{
		const CaledonEngine::GameObject* pAnchor = pScene->FindGameObject(m_anchor);
		if (pAnchor == nullptr || pAnchor->IsPendingDestroy())
			m_anchor = 0;
	}
}

/*---------------------------------------------------------------------
| --- GetObjects: Returns the selected objects in selection order --- |
---------------------------------------------------------------------*/
std::vector<CaledonEngine::GameObject*> CaledonEditor::EditorSelection::GetObjects(const CaledonEngine::Scene& scene) const
{
	std::vector<CaledonEngine::GameObject*> objects;
	for (std::uint64_t id : m_ids)
	{
		CaledonEngine::GameObject* pObject = scene.FindGameObject(id);
		if (pObject && !pObject->IsPendingDestroy())
			objects.push_back(pObject);
	}
	return objects;
}

/*-----------------------------------------------------------------------------------------------------
| --- GetTopMost: Returns the selected objects that have no selected ancestor, in the Hierarchy's --- |
| ---             order (so delete, duplicate and reparent treat a selected subtree as one item,  --- |
| ---             and keep the order things appear in)                                            --- |
-----------------------------------------------------------------------------------------------------*/
std::vector<CaledonEngine::GameObject*> CaledonEditor::EditorSelection::GetTopMost(const CaledonEngine::Scene& scene) const
{
	std::vector<CaledonEngine::GameObject*> result;

	std::vector<CaledonEngine::GameObject*> stack;
	for (auto it = scene.GetGameObjects().rbegin(); it != scene.GetGameObjects().rend(); ++it)
	{
		stack.push_back(it->get());
	}

	while (!stack.empty())
	{
		CaledonEngine::GameObject* pObject = stack.back();
		stack.pop_back();
		if (!pObject || pObject->IsPendingDestroy())
			continue;

		if (Contains(pObject->GetID()))
		{
			result.push_back(pObject);			// Its children are inside it, so they aren't visited
			continue;
		}

		const auto& children = pObject->GetChildren();
		for (auto it = children.rbegin(); it != children.rend(); ++it)
		{
			stack.push_back(it->get());
		}
	}
	return result;
}
