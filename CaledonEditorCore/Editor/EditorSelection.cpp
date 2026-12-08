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
/*------------------------------------------------------------------------
| --- Constructor: Constructs an EditorSelection with default values --- |
------------------------------------------------------------------------*/
CaledonEditor::EditorSelection::EditorSelection()
	: m_ids{}
	, m_anchor{ 0 }
{ }

/*-----------------------------------------------------------
| --- Clear: Deselects everything and clears the anchor --- |
-----------------------------------------------------------*/
void CaledonEditor::EditorSelection::Clear() noexcept
{
	m_ids.clear();
	m_anchor = 0;
}

/*---------------------------------------------------------------------------
| --- Select: Selects only the given GameObject and makes it the anchor --- |
---------------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Select(std::uint64_t id)
{
	m_ids.assign(1, id);
	m_anchor = id;
}

/*----------------------------------------------------------------------
| --- Toggle: Adds or removes a GameObject and makes it the anchor --- |
----------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Toggle(std::uint64_t id)
{
	const auto it = std::find(m_ids.begin(), m_ids.end(), id);
	if (it != m_ids.end())
		m_ids.erase(it);
	else
		m_ids.push_back(id);
	m_anchor = id;
}

/*----------------------------------------------------------------------
| --- SetRange: Replaces the selection, keeping the current anchor --- |
----------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::SetRange(const std::vector<std::uint64_t>& ids)
{
	m_ids = ids;
}

/*--------------------------------------------------------------------
| --- Set: Replaces the selection and anchors it at the first ID --- |
--------------------------------------------------------------------*/
void CaledonEditor::EditorSelection::Set(const std::vector<std::uint64_t>& ids)
{
	m_ids = ids;
	m_anchor = ids.empty() ? 0 : ids.front();
}

/*------------------------------------------------------------
| --- Contains: Returns whether a GameObject is selected --- |
------------------------------------------------------------*/
bool CaledonEditor::EditorSelection::Contains(std::uint64_t id) const noexcept
{
	return std::find(m_ids.begin(), m_ids.end(), id) != m_ids.end();
}

/*------------------------------------------------------
| --- IsEmpty: Returns whether nothing is selected --- |
------------------------------------------------------*/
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

/*----------------------------------------------------------------
| --- GetAnchor: Returns the range-selection anchor ID, or 0 --- |
----------------------------------------------------------------*/
std::uint64_t CaledonEditor::EditorSelection::GetAnchor() const noexcept
{
	return m_anchor;
}

/*-----------------------------------------------------------------
| --- GetPrimary: Returns the most recently selected ID, or 0 --- |
-----------------------------------------------------------------*/
std::uint64_t CaledonEditor::EditorSelection::GetPrimary() const noexcept
{
	return m_ids.empty() ? 0 : m_ids.back();
}

/*-----------------------------------------------------------------------------
| --- Prune: Removes IDs of GameObjects missing from or leaving the Scene --- |
-----------------------------------------------------------------------------*/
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

/*------------------------------------------------------------------------------
| --- GetObjects: Returns the live selected GameObjects in selection order --- |
------------------------------------------------------------------------------*/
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

/*-------------------------------------------------------------------------------------------------
| --- GetTopMost: Returns selected GameObjects without selected ancestors, in hierarchy order --- |
-------------------------------------------------------------------------------------------------*/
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
			// Its children are inside it, so they aren't visited
			result.push_back(pObject);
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