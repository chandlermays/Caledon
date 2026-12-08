/*------------------------------
| File: EditorTestSupport.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Support/TestSupport.h"

#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Project/Project.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>

namespace CaledonTests
{
	/*--------------------------------------------------------------------------------------------------
	| DocumentTest
	| ------------------------------------
	| Role:
	|	Fixture for Editor tests: a new project in a temp folder, an engine, and a SceneDocument
	|	with an untitled scene open.
	|
	| Responsibility:
	|	Creates the project the way the Hub does, starts the engine with its settings, opens a New
	|	Scene in the document, and hands each test the scene being edited.
	--------------------------------------------------------------------------------------------------*/
	class DocumentTest : public ::testing::Test
	{
	protected:
		TempFolder m_folder;
		CaledonEngine::Project m_project;
		std::unique_ptr<TestEngine> m_pEngine;
		std::unique_ptr<CaledonEditor::SceneDocument> m_pDocument;
		std::string m_error;

		void SetUp() override
		{
			ASSERT_FALSE(m_folder.Path().empty());
			ASSERT_TRUE(CaledonEngine::Project::Create(m_folder.Path(), "EditorTest", m_project, m_error)) << m_error;
			m_pEngine = std::make_unique<TestEngine>(CaledonEngine::SimulationState::Edit, &m_project);
			ASSERT_TRUE(m_pEngine->IsInitialized());
			m_pDocument = std::make_unique<CaledonEditor::SceneDocument>(m_project, *m_pEngine->pScenes, *m_pEngine->pRegistry, m_pEngine->pLogging);
			m_pDocument->New();
		}

		void TearDown() override
		{
			m_pDocument.reset();		// Before the engine, which owns the scenes
			m_pEngine.reset();
		}

		CaledonEditor::SceneDocument& Document()	{ return *m_pDocument; }
		CaledonEngine::Scene& EditScene()			{ return *m_pDocument->GetScene(); }
	};
}
