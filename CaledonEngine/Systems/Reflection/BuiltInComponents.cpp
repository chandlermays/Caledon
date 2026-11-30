/*------------------------------
| File: BuiltInComponents.cpp
| Author: Chandler Mays
------------------------------*/
#include "BuiltInComponents.h"

#include "Systems/Module/ComponentRegistry.h"
#include "Systems/Physics/Components/BoxCollider2D.h"
#include "Systems/Physics/Components/CapsuleCollider2D.h"
#include "Systems/Physics/Components/CircleCollider2D.h"
#include "Systems/Physics/Components/Collider2D.h"
#include "Systems/Physics/Components/RigidBody2D.h"
#include "Systems/Rendering/Camera/Camera2D.h"
#include "Systems/Rendering/Components/SpriteComponent.h"
#include "Systems/Scene/Transform.h"

/*---------------------------------------------------------------------------------------------------
| Not registered yet:
| - EdgeCollider2D: its shape is a list of points, and there is no list PropertyType yet
| - CompositeCollider2D: its geometry generation is still in progress
| Both can be created in code as before; they just can't be added from the Editor or saved in scenes.
---------------------------------------------------------------------------------------------------*/

namespace
{
	using namespace CaledonEngine;

	constexpr const char* kPhysics2D = "Physics 2D";
	constexpr const char* kRendering = "Rendering";

	/*------------------------------------------------------------------------------------------------
	| --- Create: Creates a new Component of type T for the registry (new'd; it takes ownership) --- |
	------------------------------------------------------------------------------------------------*/
	template<typename T>
	Component* Create()
	{
		return new T();
	}

	/*----------------------------------------------------------------------------------------------
	| --- CombineOptions: The names of PhysicsMaterialCombine2D, shared by friction and bounce --- |
	----------------------------------------------------------------------------------------------*/
	std::vector<std::pair<std::string, PhysicsMaterialCombine2D>> CombineOptions()
	{
		return {
			{ "Average", PhysicsMaterialCombine2D::Average },
			{ "Mean", PhysicsMaterialCombine2D::Mean },
			{ "Multiply", PhysicsMaterialCombine2D::Multiply },
			{ "Minimum", PhysicsMaterialCombine2D::Minimum },
			{ "Maximum", PhysicsMaterialCombine2D::Maximum } };
	}

	/*-----------------------------------------------------------------------------------------------------
	| --- DescribeCollider2D: The properties every collider shares. The physics material is flattened --- |
	| ---                     into the collider (friction, bounciness and how they combine) for now   --- |
	-----------------------------------------------------------------------------------------------------*/
	template<typename C>
	void DescribeCollider2D(ComponentTypeBuilder<C>& builder)
	{
		builder.template Property<bool>("IsTrigger", &Collider2D::IsTrigger, &Collider2D::SetIsTrigger)
			.Tooltip("Reports overlaps (OnTrigger callbacks) instead of colliding");
		builder.template Property<Vector2f>("Offset", &Collider2D::GetOffset, &Collider2D::SetOffset)
			.Tooltip("Moves the shape away from the GameObject's position, in local space");
		builder.template Property<float>("Density", &Collider2D::GetDensity, &Collider2D::SetDensity).Min(0.0f).Step(0.1f)
			.Tooltip("Used for the RigidBody2D's mass when it uses auto mass");
		builder.template Property<float>("Friction", &Collider2D::GetFriction, &Collider2D::SetFriction).Min(0.0f).Step(0.01f);
		builder.template Enum<PhysicsMaterialCombine2D>("FrictionCombine", &Collider2D::GetFrictionCombine, &Collider2D::SetFrictionCombine, CombineOptions());
		builder.template Property<float>("Bounciness", &Collider2D::GetBounciness, &Collider2D::SetBounciness).Range(0.0f, 1.0f).Step(0.01f);
		builder.template Enum<PhysicsMaterialCombine2D>("BounceCombine", &Collider2D::GetBounceCombine, &Collider2D::SetBounceCombine, CombineOptions());
	}

	/*-----------------------------------------------------------------
	| --- DescribeTransform: Position, rotation and scale (local) --- |
	-----------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeTransform()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "Transform";
		descriptor.create = nullptr;															// Every GameObject comes with exactly one; it can't be added or removed

		ComponentTypeBuilder<Transform> builder{ descriptor };
		builder.Category("");
		builder.Property<Vector2f>("Position", &Transform::GetLocalPosition, &Transform::SetLocalPosition)
			.Tooltip("Relative to the parent (the world position at the root)");
		builder.Property<float>("Rotation", &Transform::GetLocalRotation, &Transform::SetLocalRotation).Step(1.0f)
			.Tooltip("In degrees, counter-clockwise, relative to the parent");
		builder.Property<Vector2f>("Scale", &Transform::GetLocalScale, &Transform::SetLocalScale).Step(0.01f)
			.Tooltip("Relative to the parent");
		return descriptor;
	}

	/*----------------------------------------------------------------------------------------------
	| --- DescribeSpriteComponent: A primitive shape (type, size, color), tint, layer, texture --- |
	----------------------------------------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeSpriteComponent()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "SpriteComponent";
		descriptor.create = &Create<SpriteComponent>;

		ComponentTypeBuilder<SpriteComponent> builder{ descriptor };
		builder.Category(kRendering);
		builder.Enum<ShapeType>("Shape", &SpriteComponent::GetShapeType, &SpriteComponent::SetShapeType, {
			{ "Square", ShapeType::kSquare },
			{ "Circle", ShapeType::kCircle },
			{ "Triangle", ShapeType::kTriangle },
			{ "Capsule", ShapeType::kCapsule } });
		builder.Property<Vector2f>("Size", &SpriteComponent::GetSize, &SpriteComponent::SetSize).Min(1.0f).Step(1.0f)
			.Tooltip("In pixels; Pixels Per Unit of them make one world unit");
		builder.Property<int>("PixelsPerUnit", &SpriteComponent::GetPixelsPerUnit, &SpriteComponent::SetPixelsPerUnit).Min(1.0f).Step(1.0f)
			.Tooltip("How many pixels make one world unit (100: a 100x100 shape is 1x1 unit)");
		builder.Property<Color>("Color", &SpriteComponent::GetShapeColor, &SpriteComponent::SetShapeColor);
		builder.Property<Color>("Tint", &SpriteComponent::GetColor, [](SpriteComponent& sprite, const Color& tint) { sprite.SetColor(tint); })
			.Tooltip("Multiplied with the color when drawn");
		builder.Property<int>("Layer", &SpriteComponent::GetLayer, &SpriteComponent::SetLayer)
			.Tooltip("Draw order: higher layers are drawn on top");
		builder.Property<std::string>("Texture", &SpriteComponent::GetTexturePath, &SpriteComponent::SetTexturePath)
			.Asset({ ".png", ".jpg", ".jpeg", ".bmp" })
			.Tooltip("A project file such as Assets/Textures/Ball.png; textures are loaded once assets arrive (a later milestone)");
		return descriptor;
	}

	/*-----------------------------------------------------------------------------------------
	| --- DescribeCamera2D: The orthographic size, the background color and the main flag --- |
	-----------------------------------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeCamera2D()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "Camera2D";
		descriptor.create = &Create<Camera2D>;

		ComponentTypeBuilder<Camera2D> builder{ descriptor };
		builder.Category(kRendering);
		builder.Property<float>("OrthographicSize", &Camera2D::GetOrthographicSize, &Camera2D::SetOrthographicSize).Min(Camera2D::kMinOrthographicSize).Step(0.05f)
			.Tooltip("Half the view's height, in world units (its width follows the project's reference resolution)");
		builder.Property<Color>("BackgroundColor", &Camera2D::GetBackgroundColor, &Camera2D::SetBackgroundColor)
			.Tooltip("Fills the view before the scene is drawn");
		builder.Property<bool>("IsMain", &Camera2D::IsMain, &Camera2D::SetMain)
			.Tooltip("The first active main camera in the Hierarchy is the one the game is seen through");

		return descriptor;
	}

	/*------------------------------------------------------------------------
	| --- DescribeRigidBody2D: The body's type, mass and motion settings --- |
	------------------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeRigidBody2D()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "RigidBody2D";
		descriptor.create = &Create<RigidBody2D>;

		ComponentTypeBuilder<RigidBody2D> builder{ descriptor };
		builder.Category(kPhysics2D);
		builder.Enum<BodyType2D>("BodyType", &RigidBody2D::GetBodyType, &RigidBody2D::SetBodyType, {
			{ "Dynamic", BodyType2D::Dynamic },
			{ "Kinematic", BodyType2D::Kinematic },
			{ "Static", BodyType2D::Static } });
		builder.Property<bool>("Simulated", &RigidBody2D::IsSimulated, &RigidBody2D::SetSimulated);
		builder.Property<bool>("UseAutoMass", &RigidBody2D::GetUseAutoMass, &RigidBody2D::SetUseAutoMass)
			.Tooltip("Takes the mass from the colliders' area and density");
		builder.Property<float>("Mass", &RigidBody2D::GetMass, &RigidBody2D::SetMass).Min(0.0001f).Step(0.1f)
			.EnabledWhen([](const Component& component) { return !static_cast<const RigidBody2D&>(component).GetUseAutoMass(); })
			.Tooltip("Ignored while Use Auto Mass is on (the colliders' area x density is used instead)");
		builder.Property<float>("LinearDamping", &RigidBody2D::GetLinearDamping, &RigidBody2D::SetLinearDamping).Min(0.0f).Step(0.01f);
		builder.Property<float>("AngularDamping", &RigidBody2D::GetAngularDamping, &RigidBody2D::SetAngularDamping).Min(0.0f).Step(0.01f);
		builder.Property<float>("GravityScale", &RigidBody2D::GetGravityScale, &RigidBody2D::SetGravityScale).Step(0.01f);
		builder.Property<bool>("FreezeRotation", &RigidBody2D::GetFreezeRotation, &RigidBody2D::SetFreezeRotation);
		builder.Enum<CollisionDetectionMode2D>("CollisionDetection", &RigidBody2D::GetCollisionDetectionMode, &RigidBody2D::SetCollisionDetectionMode, {
			{ "Discrete", CollisionDetectionMode2D::Discrete },
			{ "Continuous", CollisionDetectionMode2D::Continuous } });
		builder.Enum<BodySleepMode2D>("SleepMode", &RigidBody2D::GetSleepMode, &RigidBody2D::SetSleepMode, {
			{ "NeverSleep", BodySleepMode2D::NeverSleep },
			{ "StartAwake", BodySleepMode2D::StartAwake },
			{ "StartAsleep", BodySleepMode2D::StartAsleep } });
		builder.Enum<BodyInterpolation2D>("Interpolation", &RigidBody2D::GetInterpolation, &RigidBody2D::SetInterpolation, {
			{ "None", BodyInterpolation2D::None },
			{ "Interpolate", BodyInterpolation2D::Interpolate },
			{ "Extrapolate", BodyInterpolation2D::Extrapolate } });
		builder.Property<bool>("UseFullKinematicContacts", &RigidBody2D::GetUseFullKinematicContacts, &RigidBody2D::SetUseFullKinematicContacts);
		builder.Property<Vector2f>("LinearVelocity", &RigidBody2D::GetLinearVelocity).ReadOnly().Transient()
			.Tooltip("The current velocity (runtime information, not saved)");
		builder.Property<float>("AngularVelocity", &RigidBody2D::GetAngularVelocity).ReadOnly().Transient()
			.Tooltip("The current spin, in degrees per second (runtime information, not saved)");
		return descriptor;
	}

	/*---------------------------------------------------------------------------------------
	| --- DescribeBoxCollider2D: Size and rounded corners, plus the collider properties --- |
	---------------------------------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeBoxCollider2D()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "BoxCollider2D";
		descriptor.create = &Create<BoxCollider2D>;
		descriptor.allowMultiple = true;

		ComponentTypeBuilder<BoxCollider2D> builder{ descriptor };
		builder.Category(kPhysics2D);
		builder.Property<Vector2f>("Size", &BoxCollider2D::GetSize, &BoxCollider2D::SetSize).Min(0.0f).Step(0.1f);
		builder.Property<float>("EdgeRadius", &BoxCollider2D::GetEdgeRadius, &BoxCollider2D::SetEdgeRadius).Min(0.0f).Step(0.01f)
			.Tooltip("Rounds the corners (the box grows by this much on every side)");
		DescribeCollider2D(builder);
		return descriptor;
	}

	/*------------------------------------------------------------------------
	| --- DescribeCircleCollider2D: Radius, plus the collider properties --- |
	------------------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeCircleCollider2D()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "CircleCollider2D";
		descriptor.create = &Create<CircleCollider2D>;
		descriptor.allowMultiple = true;

		ComponentTypeBuilder<CircleCollider2D> builder{ descriptor };
		builder.Category(kPhysics2D);
		builder.Property<float>("Radius", &CircleCollider2D::GetRadius, &CircleCollider2D::SetRadius).Min(0.0f).Step(0.1f);
		DescribeCollider2D(builder);
		return descriptor;
	}

	/*-------------------------------------------------------------------------------------
	| --- DescribeCapsuleCollider2D: Size and direction, plus the collider properties --- |
	-------------------------------------------------------------------------------------*/
	ComponentTypeDescriptor DescribeCapsuleCollider2D()
	{
		ComponentTypeDescriptor descriptor;
		descriptor.name = "CapsuleCollider2D";
		descriptor.create = &Create<CapsuleCollider2D>;
		descriptor.allowMultiple = true;

		ComponentTypeBuilder<CapsuleCollider2D> builder{ descriptor };
		builder.Category(kPhysics2D);
		builder.Property<Vector2f>("Size", &CapsuleCollider2D::GetSize, &CapsuleCollider2D::SetSize).Min(0.0f).Step(0.1f);
		builder.Enum<CapsuleDirection2D>("Direction", &CapsuleCollider2D::GetDirection, &CapsuleCollider2D::SetDirection, {
			{ "Horizontal", CapsuleDirection2D::Horizontal },
			{ "Vertical", CapsuleDirection2D::Vertical } });
		DescribeCollider2D(builder);
		return descriptor;
	}
}

/*----------------------------------------------------------------------------------------------------
| --- RegisterBuiltInComponents: Registers the engine's own Component types and their properties --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEngine::RegisterBuiltInComponents(ComponentRegistry& registry)
{
	registry.Register(DescribeTransform());
	registry.Register(DescribeSpriteComponent());
	registry.Register(DescribeCamera2D());
	registry.Register(DescribeRigidBody2D());
	registry.Register(DescribeBoxCollider2D());
	registry.Register(DescribeCircleCollider2D());
	registry.Register(DescribeCapsuleCollider2D());
}
