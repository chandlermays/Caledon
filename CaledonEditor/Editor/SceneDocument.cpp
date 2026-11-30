/*------------------------------
| File: SceneDocument.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneDocument.h"

#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Reflection/ComponentTypeDescriptor.h"
#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Scene/Component.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"

#include <system_error>

namespace
{
	using namespace CaledonEngine;

	/*--------------------------------------------------------------------------------------------
	| --- ForEachGameObject: Visits every GameObject in a Scene, children after their parent --- |
	--------------------------------------------------------------------------------------------*/
	template<typename Visit>
	void ForEachGameObject(const Scene& scene, Visit&& visit)
	{
		std::vector<GameObject*> stack;
		for (const auto& pRoot : scene.GetGameObjects())
		{
			stack.push_back(pRoot.get());
		}

		while (!stack.empty())
		{
			GameObject* pObject = stack.back();
			stack.pop_back();
			if (pObject == nullptr)
				continue;

			visit(*pObject);
			for (const auto& pChild : pObject->GetChildren())
			{
				stack.push_back(pChild.get());
			}
		}
	}

	/*--------------------------------------------------------------------------------------------
	| --- RefersTo: Checks a scene file's component properties for a string naming the path, --- |
	| ---           or something inside it (property values only, not GameObject names)      --- |
	--------------------------------------------------------------------------------------------*/
	bool RefersTo(const Json& value, const AssetPath& path)
	{
		if (value.is_string())
			return AssetPath{ value.get_ref<const std::string&>() }.IsSameOrUnder(path);

		if (value.is_structured())
		{
			for (const auto& item : value)
			{
				if (RefersTo(item, path))
					return true;
			}
		}
		return false;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------
| --- Constructor: Constructs the SceneDocument (no scene yet) --- |
------------------------------------------------------------------*/
CaledonEditor::SceneDocument::SceneDocument(CaledonEngine::Project& project, CaledonEngine::SceneSubsystem& scenes, const CaledonEngine::ComponentRegistry& registry, CaledonEngine::LoggingSubsystem* pLogging)
	: m_project{ project }
	, m_scenes{ scenes }
	, m_registry{ registry }
	, m_pLogging{ pLogging }
	, m_pScene{ nullptr }
	, m_path{}
	, m_hasReportedMissingFile{ false }
{
}

/*--------------------------------------------------------------------
| --- New: Opens an untitled scene with only a Main Camera in it --- |
--------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::New()
{
	auto pScene = std::make_unique<Scene>();
	pScene->SetName("Untitled");
	pScene->AddGameObject(Camera2D::CreateMainCameraObject());
	Replace(std::move(pScene), AssetPath{});
}

/*--------------------------------------------------------------------------------------------------
| --- Open: Opens a scene file in place of the open scene. If it can't be read, the open scene --- |
| ---       stays and the reason is returned (warnings about its contents are only logged)     --- |
--------------------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::Open(const AssetPath& path, std::string& outError)
{
	SceneSerializer serializer{ m_registry, m_pLogging };
	serializer.SetAssetRoot(m_project.GetRootDirectory());

	std::unique_ptr<Scene> pScene = serializer.LoadFromFile(m_project.Resolve(path));
	if (!pScene)
	{
		outError = "'" + path.GetString() + "' could not be opened" + (serializer.GetWarnings().empty() ? std::string{} : ": " + serializer.GetWarnings().back());
		return false;
	}

	Replace(std::move(pScene), path);
	return true;
}

/*----------------------------------------------------------------------------------
| --- Save: Saves to the scene's file (an untitled scene has none: use SaveAs) --- |
----------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::Save(std::string& outError)
{
	if (!m_pScene)
	{
		outError = "There is no open scene";
		return false;
	}
	if (m_path.IsEmpty())
	{
		outError = "The scene has no file yet; use Save As";
		return false;
	}

	SceneSerializer serializer{ m_registry, m_pLogging };
	if (!serializer.SaveToFile(*m_pScene, m_project.Resolve(m_path)))
	{
		outError = "'" + m_path.GetString() + "' could not be saved" + (serializer.GetWarnings().empty() ? std::string{} : ": " + serializer.GetWarnings().back());
		return false;
	}

	m_hasReportedMissingFile = false;
	m_history.MarkSaved();
	m_isDirtyOutsideHistory = false;
	SyncDirtyFlag();
	return true;
}

/*-----------------------------------------------------------------------------------------------
| --- SaveAs: Saves to a new file, which becomes the scene's file and name. The first scene --- |
| ---         saved in a project with an empty scene list becomes its startup scene         --- |
-----------------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::SaveAs(const AssetPath& path, std::string& outError)
{
	if (!m_pScene)
	{
		outError = "There is no open scene";
		return false;
	}
	if (!path.IsValid() || !path.HasExtension(".scene"))
	{
		outError = "'" + path.GetString() + "' is not a .scene path inside the project";
		return false;
	}

	const AssetPath previousPath = m_path;
	const std::string previousName = m_pScene->GetName();

	m_path = path;
	m_pScene->SetName(path.GetStem());
	if (!Save(outError))
	{
		m_path = previousPath;
		m_pScene->SetName(previousName);
		return false;
	}

	if (m_project.GetScenes().empty() && m_project.AddScene(path))
	{
		std::string manifestError;
		if (!SaveManifest(manifestError))
			Warn(manifestError);
	}
	return true;
}

/*------------------------------------------------------------------------------------------
| --- CreateSceneFile: Writes a new scene file (only a Main Camera) without opening it --- |
| ---                  (the Project panel's New Scene)                                 --- |
------------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::CreateSceneFile(const AssetPath& path, std::string& outError) const
{
	Scene scene;
	scene.SetName(path.GetStem());
	scene.AddGameObject(Camera2D::CreateMainCameraObject());

	SceneSerializer serializer{ m_registry, m_pLogging };
	if (!serializer.SaveToFile(scene, m_project.Resolve(path)))
	{
		outError = "'" + path.GetString() + "' could not be created";
		return false;
	}
	return true;
}

/*------------------------------------------
| --- GetScene: Returns the open scene --- |
------------------------------------------*/
CaledonEngine::Scene* CaledonEditor::SceneDocument::GetScene() const noexcept
{
	return m_pScene;
}

/*--------------------------------------------------------------
| --- GetPath: Returns the scene's file (empty = untitled) --- |
--------------------------------------------------------------*/
const CaledonEngine::AssetPath& CaledonEditor::SceneDocument::GetPath() const noexcept
{
	return m_path;
}

/*-----------------------------------------------------
| --- HasFile: Checks if the scene was ever saved --- |
-----------------------------------------------------*/
bool CaledonEditor::SceneDocument::HasFile() const noexcept
{
	return !m_path.IsEmpty();
}

/*--------------------------------------------------------------------------
| --- GetDisplayName: Returns the scene's name ("Untitled" if no file) --- |
--------------------------------------------------------------------------*/
std::string CaledonEditor::SceneDocument::GetDisplayName() const
{
	return m_path.IsEmpty() ? std::string{ "Untitled" } : m_path.GetStem();
}

/*---------------------------------------------
| --- IsDirty: Checks for unsaved changes --- |
---------------------------------------------*/
bool CaledonEditor::SceneDocument::IsDirty() const
{
	return m_pScene != nullptr && (m_isDirtyOutsideHistory || !m_history.IsAtSavePoint());
}

/*--------------------------------------------------------------------------------------------
| --- MarkSceneDirty: Records an unsaved change. Every Editor edit goes through here, so --- |
| ---                 undo/redo has one place to hook into later                         --- |
--------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::MarkSceneDirty()
{
	m_isDirtyOutsideHistory = true;
	SyncDirtyFlag();
}

/*-------------------------------------------------------------------------------------------
| --- Execute: Applies an edit and records it for undo; false (and nothing recorded) if --- |
| ---          it couldn't apply                                                        --- |
-------------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::Execute(std::unique_ptr<EditorCommand> pCommand)
{
	if (!m_pScene)
		return false;

	CommandContext context = MakeContext();
	const bool hasApplied = m_history.Execute(std::move(pCommand), context);
	SyncDirtyFlag();
	return hasApplied;
}

/*-------------------------------------------------------------------------------------
| --- PushApplied: Records an edit that is already applied (a drag, once it ends) --- |
-------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::PushApplied(std::unique_ptr<EditorCommand> pCommand)
{
	m_history.PushApplied(std::move(pCommand));
	SyncDirtyFlag();
}

/*-------------------------------------
| --- Undo: Reverts the last edit --- |
-------------------------------------*/
bool CaledonEditor::SceneDocument::Undo()
{
	if (!m_pScene)
		return false;

	CommandContext context = MakeContext();
	const bool hasUndone = m_history.Undo(context);
	SyncDirtyFlag();
	return hasUndone;
}

/*-----------------------------------------------
| --- Redo: Re-applies the last undone edit --- |
-----------------------------------------------*/
bool CaledonEditor::SceneDocument::Redo()
{
	if (!m_pScene)
		return false;

	CommandContext context = MakeContext();
	const bool hasRedone = m_history.Redo(context);
	SyncDirtyFlag();
	return hasRedone;
}

/*---------------------------------------------------------------------
| --- GetHistory: Returns the undo/redo stack (for the Edit menu) --- |
---------------------------------------------------------------------*/
const CaledonEditor::CommandHistory& CaledonEditor::SceneDocument::GetHistory() const noexcept
{
	return m_history;
}

/*--------------------------------------------------------------------------------
| --- MakeContext: Returns what commands work on (the open scene must exist) --- |
--------------------------------------------------------------------------------*/
CaledonEditor::CommandContext CaledonEditor::SceneDocument::MakeContext() const
{
	return CommandContext{ *m_pScene, m_registry, m_pLogging };
}

/*----------------------------------------------
| --- GetProject: Returns the open project --- |
----------------------------------------------*/
const CaledonEngine::Project& CaledonEditor::SceneDocument::GetProject() const noexcept
{
	return m_project;
}

/*--------------------------------------------------------
| --- GetRegistry: Returns the Component descriptors --- |
--------------------------------------------------------*/
const CaledonEngine::ComponentRegistry& CaledonEditor::SceneDocument::GetRegistry() const noexcept
{
	return m_registry;
}

/*-------------------------------------------------------------------------------------------------
| --- OnAssetMoved: Follows a rename or move done in the Project panel. The open scene's file --- |
| ---               and its AssetPath properties, and the manifest's scene list, are updated. --- |
| ---               Other scene files are not rewritten yet: the ones that still refer to the --- |
| ---               old path are returned, so the panel can warn about them                   --- |
-------------------------------------------------------------------------------------------------*/
std::vector<CaledonEngine::AssetPath> CaledonEditor::SceneDocument::OnAssetMoved(const AssetPath& from, const AssetPath& to)
{
	if (m_pScene && !m_path.IsEmpty())
	{
		if (std::optional<AssetPath> movedPath = m_path.Rebase(from, to))
		{
			m_path = std::move(*movedPath);
			m_pScene->SetName(m_path.GetStem());
			m_pScene->SetFilePath(m_project.Resolve(m_path).string());
		}
	}

	if (RebaseReferences(from, to) > 0)
	{
		MarkSceneDirty();
	}

	if (m_project.RebaseScenes(from, to) > 0)
	{
		std::string error;
		if (!SaveManifest(error))
			Warn(error);
	}

	return FindScenesReferencing(from);
}

/*----------------------------------------------------------------------------------------------------
| --- OnAssetDeleted: Follows a delete done in the Project panel. If the open scene's file went, --- |
| ---                 an untitled empty scene replaces it; deleted scenes leave the scene list.  --- |
| ---                 References to other deleted files keep their paths (shown as missing)      --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::OnAssetDeleted(const AssetPath& path)
{
	if (!m_path.IsEmpty() && m_path.IsSameOrUnder(path))
	{
		Warn("The open scene '" + m_path.GetString() + "' was deleted, so an untitled scene was opened");
		New();
	}

	if (m_project.RemoveScenesUnder(path) > 0)
	{
		std::string error;
		if (!SaveManifest(error))
			Warn(error);
	}
}

/*--------------------------------------------------------------------------------------------------
| --- CheckFileStillExists: Called when the Editor regains focus. If the open scene's file was --- |
| ---                       deleted or moved outside the Editor, the scene stays in memory and --- |
| ---                       is marked dirty, so saving writes it back                          --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::CheckFileStillExists()
{
	if (!m_pScene || m_path.IsEmpty())
		return;

	std::error_code error;
	if (std::filesystem::exists(m_project.Resolve(m_path), error))
	{
		m_hasReportedMissingFile = false;
		return;
	}

	MarkSceneDirty();
	if (!m_hasReportedMissingFile)
	{
		Warn("The open scene's file '" + m_path.GetString() + "' is gone; the scene is kept in memory and saving writes it back");
		m_hasReportedMissingFile = true;
	}
}

/*------------------------------------------------------------------------------------------------
| --- RebaseReferences: Updates every AssetPath property in the open scene that is 'from' or --- |
| ---                   inside it; returns how many changed                                  --- |
------------------------------------------------------------------------------------------------*/
std::size_t CaledonEditor::SceneDocument::RebaseReferences(const AssetPath& from, const AssetPath& to)
{
	if (!m_pScene)
		return 0;

	std::size_t count = 0;
	ForEachGameObject(*m_pScene, [&](GameObject& gameObject)
		{
			for (const auto& pComponent : gameObject.GetAllComponents())
			{
				const ComponentTypeDescriptor* pDescriptor = pComponent ? m_registry.GetDescriptor(pComponent->GetTypeName()) : nullptr;
				if (!pDescriptor)
					continue;

				for (const PropertyDescriptor& property : pDescriptor->properties)
				{
					if (property.type != PropertyType::AssetPath || property.IsReadOnly())
						continue;

					const AssetPath current{ std::get<std::string>(property.Get(*pComponent)) };
					if (std::optional<AssetPath> rebased = current.Rebase(from, to))
					{
						if (property.Set(*pComponent, PropertyValue{ rebased->GetString() }))
							++count;
					}
				}
			}
		});
	return count;
}

/*----------------------------------------------------------------------------------------------------
| --- FindScenesReferencing: Lists the scene files under Assets/ (other than the open one) whose --- |
| ---                        component properties refer to the path or something inside it       --- |
----------------------------------------------------------------------------------------------------*/
std::vector<CaledonEngine::AssetPath> CaledonEditor::SceneDocument::FindScenesReferencing(const AssetPath& path) const
{
	std::vector<AssetPath> scenes;
	const std::filesystem::path assets = m_project.Resolve(AssetPath{ "Assets" });

	std::error_code error;
	for (std::filesystem::recursive_directory_iterator it{ assets, std::filesystem::directory_options::skip_permission_denied, error }, end; !error && it != end; it.increment(error))
	{
		if (!it->is_regular_file(error))
			continue;

		const AssetPath scenePath = m_project.MakeAssetPath(it->path());
		if (!scenePath.HasExtension(".scene") || scenePath == m_path)
			continue;

		std::string text;
		std::string readError;
		if (!JsonFile::ReadText(it->path(), text, readError))
			continue;

		const Json root = Json::parse(text, nullptr, false);
		if (!root.is_object() || !root.contains("gameObjects") || !root["gameObjects"].is_array())
			continue;

		bool refers = false;
		for (const Json& gameObject : root["gameObjects"])
		{
			if (!gameObject.is_object() || !gameObject.contains("components") || !gameObject["components"].is_array())
				continue;

			for (const Json& component : gameObject["components"])
			{
				refers = refers || (component.is_object() && component.contains("properties") && RefersTo(component["properties"], path));
			}
		}

		if (refers)
			scenes.push_back(scenePath);
	}
	return scenes;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*-------------------------------------------------------------------------------------------------
| --- Replace: Swaps the open scene for another. The old one leaves the SceneSubsystem first, --- |
| ---          so the new one becomes current (and its gravity is applied)                    --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::Replace(std::unique_ptr<Scene> pScene, AssetPath path)
{
	if (m_pScene)
	{
		m_scenes.RemoveScene(m_pScene);
		m_pScene = nullptr;
	}

	Scene* pNewScene = pScene.get();
	if (m_scenes.AddScene(std::move(pScene)))
	{
		m_pScene = pNewScene;
		m_scenes.SetCurrentScene(m_pScene);
		m_path = std::move(path);
	}
	else
	{
		m_path = AssetPath{};
	}
	m_hasReportedMissingFile = false;
	m_history.Clear();
	m_isDirtyOutsideHistory = false;
	SyncDirtyFlag();
}

/*--------------------------------------------------------------------------------------------
| --- SyncDirtyFlag: Copies IsDirty into the Scene's own flag, so engine code that reads --- |
| ---                Scene::IsDirty agrees with the Editor                               --- |
--------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::SyncDirtyFlag()
{
	if (m_pScene)
	{
		m_pScene->SetDirty(IsDirty());
	}
}

/*----------------------------------------------------------------------------
| --- SaveManifest: Writes the project file after its scene list changed --- |
----------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::SaveManifest(std::string& outError)
{
	if (m_project.Save())
		return true;

	outError = m_project.GetWarnings().empty() ? "The project file could not be saved" : m_project.GetWarnings().back();
	return false;
}

/*--------------------------------------------------
| --- Warn: Logs a warning (if there is a log) --- |
--------------------------------------------------*/
void CaledonEditor::SceneDocument::Warn(const std::string& message) const
{
	if (m_pLogging)
	{
		m_pLogging->Log(LogLevel::Warning, "Editor", message);
	}
}
