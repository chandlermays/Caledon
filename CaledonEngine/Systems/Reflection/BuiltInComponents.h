/*------------------------------
| File: BuiltInComponents.h
| Author: Chandler Mays
------------------------------*/
#pragma once

/*---------------------------------------------------------------------------------------------------
| BuiltInComponents
| ------------------------------------
| Role:
|	Defines and registers the engine's built-in Component types with the ComponentRegistry.
|
| Responsibility:
|	Provides the type descriptors, creation functions, categories, and editable property
|	metadata used by the engine's built-in components. Registers Transform, SpriteComponent,
|	Camera2D, RigidBody2D, BoxCollider2D, CircleCollider2D, and CapsuleCollider2D, exposing
|	their properties, tooltips, constraints, enum options, and runtime-only fields to systems
|	that consume the registry, such as the Editor and scene serialization. Shares common
|	collider property definitions across collider types and supplies the available physics
|	material combination options. Components without supported property types or completed
|	implementations, such as EdgeCollider2D and CompositeCollider2D, are not registered yet.
---------------------------------------------------------------------------------------------------*/

namespace CaledonEngine
{
	class ComponentRegistry;

	void RegisterBuiltInComponents(ComponentRegistry& registry);						// Registers the engine's own Component types and their properties
}