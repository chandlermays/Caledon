/*------------------------------
| File: MissingComponent.cpp
| Author: Chandler Mays
------------------------------*/
#include "MissingComponent.h"

#include <utility>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-----------------------------------------------------------------------------------------------
| --- Constructor: Keeps the type name and the JSON entry of a Component that couldn't load --- |
-----------------------------------------------------------------------------------------------*/
CaledonEngine::MissingComponent::MissingComponent(std::string originalTypeName, std::string serializedData)
	: Component()
	, m_originalTypeName{ std::move(originalTypeName) }
	, m_serializedData{ std::move(serializedData) }
{ }

/*-------------------------------------------------
| --- GetTypeName: Returns "MissingComponent" --- |
-------------------------------------------------*/
const std::string& CaledonEngine::MissingComponent::GetTypeName() const
{
	static const std::string typeName = "MissingComponent";
	return typeName;
}

/*------------------------------------------------------------------------
| --- GetOriginalTypeName: Returns the type the scene file asked for --- |
------------------------------------------------------------------------*/
const std::string& CaledonEngine::MissingComponent::GetOriginalTypeName() const noexcept
{
	return m_originalTypeName;
}

/*-----------------------------------------------------------------------------
| --- GetSerializedData: Returns the component's JSON entry from the file --- |
-----------------------------------------------------------------------------*/
const std::string& CaledonEngine::MissingComponent::GetSerializedData() const noexcept
{
	return m_serializedData;
}
