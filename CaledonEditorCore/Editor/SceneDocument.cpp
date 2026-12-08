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

	/*-----------------------------------------------------------------
	| --- ForEachGameObject: Visits every GameObject in the Scene --- |
	-----------------------------------------------------------------*/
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

	/*---------------------------------------------------------------------------
	| --- RefersTo: Returns whether JSON holds a path at or under the asset --- |
	---------------------------------------------------------------------------*/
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
/*-----------------------------------------------------------------------
| --- Constructor: Constructs the SceneDocument with default values --- |
-----------------------------------------------------------------------*/
CaledonEditor::SceneDocument::SceneDocument(CaledonEngine::Project& project, CaledonEngine::SceneSubsystem& scenes, const CaledonEngine::ComponentRegistry& registry, CaledonEngine::LoggingSubsystem* pLogging)
	: m_project{ project }
	, m_scenes{ scenes }
	, m_registry{ registry }
	, m_pLogging{ pLogging }
	, m_pScene{ nullptr }
	, m_pPlayScene{ nullptr }
	, m_path{}
	, m_history{}
	, m_hasReportedMissingFile{ false }
	, m_isDirtyOutsideHistory{ false }
{ }

/*---------------------------------------------------------
| --- New: Opens an untitled Scene with a main camera --- |
---------------------------------------------------------*/
void CaledonEditor::SceneDocument::New()
{
	EndPlay();

	auto pScene = std::make_unique<Scene>();
	pScene->SetName("Untitled");
	pScene->AddGameObject(Camera2D::CreateMainCameraObject());
	Replace(std::move(pScene), AssetPath{});
}

/*-----------------------------------------
| --- Open: Loads a Scene from a file --- |
-----------------------------------------*/
bool CaledonEditor::SceneDocument::Open(const AssetPath& path, std::string& outError)
{
	if (IsPlaying())
	{
		outError = "Stop Play mode first";
		return false;
	}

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

/*-------------------------------------------
| --- Save: Saves the Scene to its file --- |
-------------------------------------------*/
bool CaledonEditor::SceneDocument::Save(std::string& outError)
{
	if (IsPlaying())
	{
		outError = "Stop Play mode first";
		return false;
	}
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

/*-----------------------------------------------
| --- SaveAs: Saves the Scene to a new file --- |
-----------------------------------------------*/
bool CaledonEditor::SceneDocument::SaveAs(const AssetPath& path, std::string& outError)
{
	if (IsPlaying())
	{
		outError = "Stop Play mode first";
		return false;
	}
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

/*---------------------------------------------------------------------
| --- CreateSceneFile: Writes a new Scene file without opening it --- |
---------------------------------------------------------------------*/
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

/*----------------------------------------------------------------------------------------------------------------
| --- GetScene: Returns the Scene the panels show and edit: the Play copy while playing, else the open Scene --- |
----------------------------------------------------------------------------------------------------------------*/
CaledonEngine::Scene* CaledonEditor::SceneDocument::GetScene() const noexcept
{
	return m_pPlayScene ? m_pPlayScene : m_pScene;
}

/*----------------------------------------------------------------------------------
| --- GetEditScene: Returns the open Scene (the one saved), even while playing --- |
----------------------------------------------------------------------------------*/
CaledonEngine::Scene* CaledonEditor::SceneDocument::GetEditScene() const noexcept
{
	return m_pScene;
}

/*--------------------------------------------------------------------------------------
| --- BeginPlay: Copies the open Scene into a Play copy and makes the copy current --- |
--------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::BeginPlay(std::string& outError)
{
	if (IsPlaying())
		return true;
	if (!m_pScene)
	{
		outError = "There is no open scene";
		return false;
	}

	SceneSerializer serializer{ m_registry, m_pLogging };
	serializer.SetAssetRoot(m_project.GetRootDirectory());

	std::string text;
	std::unique_ptr<Scene> pCopy = serializer.SaveToString(*m_pScene, text) ? serializer.LoadFromString(text) : nullptr;
	if (!pCopy)
	{
		outError = "The scene could not be copied for Play mode" + (serializer.GetWarnings().empty() ? std::string{} : ": " + serializer.GetWarnings().back());
		return false;
	}

	pCopy->SetName(m_pScene->GetName());
	pCopy->SetFilePath(m_pScene->GetFilePath());

	Scene* pPlayScene = pCopy.get();
	if (!m_scenes.AddScene(std::move(pCopy)))
	{
		outError = "The Play copy of the scene failed to initialize";
		return false;
	}

	m_pPlayScene = pPlayScene;
	m_scenes.SetCurrentScene(m_pPlayScene);
	return true;
}

/*------------------------------------------------------------------------------------------------
| --- EndPlay: Makes the open Scene current again (its physics active, its gravity applied), --- |
| ---          then destroys the Play copy at once, with everything done to it while playing --- |
------------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::EndPlay()
{
	if (!m_pPlayScene)
		return;

	Scene* pPlayScene = m_pPlayScene;
	m_pPlayScene = nullptr;

	if (m_pScene)
	{
		m_scenes.SetCurrentScene(m_pScene);
	}
	m_scenes.RemoveScene(pPlayScene);
}

/*-------------------------------------------------------
| --- IsPlaying: Returns whether a Play copy exists --- |
-------------------------------------------------------*/
bool CaledonEditor::SceneDocument::IsPlaying() const noexcept
{
	return m_pPlayScene != nullptr;
}

/*------------------------------------------------
| --- GetPath: Returns the open Scene's file --- |
------------------------------------------------*/
const CaledonEngine::AssetPath& CaledonEditor::SceneDocument::GetPath() const noexcept
{
	return m_path;
}

/*-------------------------------------------------------
| --- HasFile: Returns whether the Scene has a file --- |
-------------------------------------------------------*/
bool CaledonEditor::SceneDocument::HasFile() const noexcept
{
	return !m_path.IsEmpty();
}

/*--------------------------------------------------------------------
| --- GetDisplayName: Returns the Scene's file name, or Untitled --- |
--------------------------------------------------------------------*/
std::string CaledonEditor::SceneDocument::GetDisplayName() const
{
	return m_path.IsEmpty() ? std::string{ "Untitled" } : m_path.GetStem();
}

/*----------------------------------------------------------------
| --- IsDirty: Returns whether the Scene has unsaved changes --- |
----------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::IsDirty() const
{
	return m_pScene != nullptr && (m_isDirtyOutsideHistory || !m_history.IsAtSavePoint());
}

/*----------------------------------------------------------------------------------------------
| --- MarkSceneDirty: Marks a change made outside the undo history (ignored while playing) --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::MarkSceneDirty()
{
	// Changes to the Play copy are thrown away on Stop, so they never make the open Scene dirty
	if (IsPlaying())
		return;

	m_isDirtyOutsideHistory = true;
	SyncDirtyFlag();
}

/*-----------------------------------------------------------------------------------------------------
| --- Execute: Applies a command and records it (while playing, applies it to the Play copy only) --- |
-----------------------------------------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::Execute(std::unique_ptr<EditorCommand> pCommand)
{
	if (!m_pScene)
		return false;

	// While playing, the command changes the Play copy and is then dropped: nothing is recorded
	if (IsPlaying())
	{
		CommandContext context = MakeContext();
		return pCommand && pCommand->Apply(context);
	}

	CommandContext context = MakeContext();
	const bool hasApplied = m_history.Execute(std::move(pCommand), context);
	SyncDirtyFlag();
	return hasApplied;
}

/*-----------------------------------------------------------------------------------------
| --- PushApplied: Records a command that was already applied (dropped while playing) --- |
-----------------------------------------------------------------------------------------*/
void CaledonEditor::SceneDocument::PushApplied(std::unique_ptr<EditorCommand> pCommand)
{
	// Already applied to the Play copy; nothing is recorded while playing
	if (IsPlaying())
		return;

	m_history.PushApplied(std::move(pCommand));
	SyncDirtyFlag();
}

/*----------------------------------------------------------------
| --- Undo: Reverts the last command (nothing while playing) --- |
----------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::Undo()
{
	if (!m_pScene || IsPlaying())
		return false;

	CommandContext context = MakeContext();
	const bool hasUndone = m_history.Undo(context);
	SyncDirtyFlag();
	return hasUndone;
}

/*------------------------------------------------------------------
| --- Redo: Reapplies the next command (nothing while playing) --- |
------------------------------------------------------------------*/
bool CaledonEditor::SceneDocument::Redo()
{
	if (!m_pScene || IsPlaying())
		return false;

	CommandContext context = MakeContext();
	const bool hasRedone = m_history.Redo(context);
	SyncDirtyFlag();
	return hasRedone;
}

/*----------------------------------------------
| --- GetHistory: Returns the undo history --- |
----------------------------------------------*/
const CaledonEditor::CommandHistory& CaledonEditor::SceneDocument::GetHistory() const noexcept
{
	return m_history;
}

/*----------------------------------------------------------------------------------------
| --- MakeContext: Returns the context commands run in (the Play copy while playing) --- |
----------------------------------------------------------------------------------------*/
CaledonEditor::CommandContext CaledonEditor::SceneDocument::MakeContext() const
{
	return CommandContext{ *GetScene(), m_registry, m_pLogging };
}

/*----------------------------------------------
| --- GetProject: Returns the open project --- |
----------------------------------------------*/
const CaledonEngine::Project& CaledonEditor::SceneDocument::GetProject() const noexcept
{
	return m_project;
}

/*-----------------------------------------------------
| --- GetRegistry: Returns the Component registry --- |
-----------------------------------------------------*/
const CaledonEngine::ComponentRegistry& CaledonEditor::SceneDocument::GetRegistry() const noexcept
{
	return m_registry;
}

/*---------------------------------------------------------------------------------------------------
| --- OnAssetMoved: Updates paths after an asset moves, returning other Scenes that refer to it --- |
---------------------------------------------------------------------------------------------------*/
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

/*-----------------------------------------------------------------------------------------
| --- OnAssetDeleted: Updates the open Scene and Scene list after an asset is deleted --- |
-----------------------------------------------------------------------------------------*/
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

/*-----------------------------------------------------------------------------
| --- CheckFileStillExists: Marks the Scene dirty if its file was removed --- |
-----------------------------------------------------------------------------*/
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

/*-------------------------------------------------------------------------------------------------
| --- RebaseReferences: Updates AssetPath properties after a move, returning how many changed --- |
-------------------------------------------------------------------------------------------------*/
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

/*---------------------------------------------------------------------------------
| --- FindScenesReferencing: Returns other Scene files that refer to an asset --- |
---------------------------------------------------------------------------------*/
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
/*--------------------------------------------------------------
| --- Replace: Swaps in a new Scene and resets the history --- |
--------------------------------------------------------------*/
void CaledonEditor::SceneDocument::Replace(std::unique_ptr<Scene> pScene, AssetPath path)
{
	EndPlay();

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

/*--------------------------------------------------------------
| --- SyncDirtyFlag: Copies the dirty state onto the Scene --- |
--------------------------------------------------------------*/
void CaledonEditor::SceneDocument::SyncDirtyFlag()
{
	if (m_pScene)
	{
		m_pScene->SetDirty(IsDirty());
	}
}

/*----------------------------------------------
| --- SaveManifest: Saves the project file --- |
----------------------------------------------*/
bool CaledonEditor::SceneDocument::SaveManifest(std::string& outError)
{
	if (m_project.Save())
		return true;

	outError = m_project.GetWarnings().empty() ? "The project file could not be saved" : m_project.GetWarnings().back();
	return false;
}

/*------------------------------
| --- Warn: Logs a warning --- |
------------------------------*/
void CaledonEditor::SceneDocument::Warn(const std::string& message) const
{
	if (m_pLogging)
	{
		m_pLogging->Log(LogLevel::Warning, "Editor", message);
	}
}