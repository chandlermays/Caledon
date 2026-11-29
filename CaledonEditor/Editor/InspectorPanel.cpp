/*------------------------------
| File: InspectorPanel.cpp
| Author: Chandler Mays
------------------------------*/
#include "InspectorPanel.h"

#include "Editor/EditorSelection.h"
#include "Editor/EditorSettings.h"
#include "Editor/ProjectPanel.h"
#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Module/ModuleSubsystem.h"
#include "CaledonEngine/Systems/Physics/LayerRegistry.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/MissingComponent.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <ImGUI/imgui.h>
#include <ImGUI/imgui_internal.h>										// ImGuiItemFlags_MixedValue

#include <algorithm>
#include <cfloat>
#include <system_error>

namespace
{
	using namespace CaledonEngine;

	const ImVec4 kMissingColor{ 0.95f, 0.40f, 0.40f, 1.0f };

	/*-------------------------------------------------------------------------------------------
	| --- InputString: An ImGui text field over a std::string (it grows as you type), using --- |
	| ---              ImGui's resize callback (see imgui_stdlib.cpp)                       --- |
	-------------------------------------------------------------------------------------------*/
	int ResizeCallback(ImGuiInputTextCallbackData* pData)
	{
		if (pData->EventFlag == ImGuiInputTextFlags_CallbackResize)
		{
			auto* pText = static_cast<std::string*>(pData->UserData);
			pText->resize(static_cast<std::size_t>(pData->BufTextLen));
			pData->Buf = pText->data();
		}
		return 0;
	}

	bool InputString(const char* label, std::string& text, ImGuiInputTextFlags flags = 0)
	{
		return ImGui::InputText(label, text.data(), text.capacity() + 1, flags | ImGuiInputTextFlags_CallbackResize, &ResizeCallback, &text);
	}

	/*---------------------------------------------------------------------------------------------
	| --- DisplayName: Turns a type name into words ("SpriteComponent" -> "Sprite Component") --- |
	---------------------------------------------------------------------------------------------*/
	std::string DisplayName(const std::string& name)
	{
		PropertyDescriptor display;
		display.name = name;
		return display.GetDisplayName();
	}

	/*-------------------------------------------------------------------------
	| --- IsMixed: Checks if the values differ (several objects selected) --- |
	-------------------------------------------------------------------------*/
	bool IsMixed(const std::vector<PropertyValue>& values)
	{
		return std::any_of(values.begin(), values.end(), [&values](const PropertyValue& value) { return !(value == values.front()); });
	}

	/*---------------------------------------------------------------------------------------------
	| --- BeginRow: Starts a two-column row: the label (with its tooltip) and the widget cell --- |
	---------------------------------------------------------------------------------------------*/
	void BeginRow(const std::string& label, const std::string& tooltip)
	{
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label.c_str());
		if (!tooltip.empty())
			ImGui::SetItemTooltip("%s", tooltip.c_str());

		ImGui::TableSetColumnIndex(1);
		ImGui::SetNextItemWidth(-FLT_MIN);
	}

	/*-------------------------------------------------------------------------------
	| --- ToFloats / FromFloats: Converts a Color to the 0-1 floats ImGui edits --- |
	-------------------------------------------------------------------------------*/
	void ToFloats(const Color& color, float(&out)[4])
	{
		out[0] = color.r / 255.0f;
		out[1] = color.g / 255.0f;
		out[2] = color.b / 255.0f;
		out[3] = color.a / 255.0f;
	}

	Color FromFloats(const float(&in)[4])
	{
		const auto channel = [](float value) { return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); };
		return Color{ channel(in[0]), channel(in[1]), channel(in[2]), channel(in[3]) };
	}

	/*-------------------------------------------------------------------------------------------
	| --- KeyOf: Names a widget by the Component it edits and the property, so an edit that --- |
	| ---        lasts several frames is recognised again                                   --- |
	-------------------------------------------------------------------------------------------*/
	std::string KeyOf(const Component& component, const std::string& property)
	{
		const CaledonEditor::ComponentRef ref = CaledonEditor::ComponentRef::Of(component);
		return std::to_string(ref.objectId) + "/" + ref.typeName + "/" + std::to_string(ref.occurrence) + "/" + property;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------------------
| --- Constructor: Constructs the Inspector and reads its Local/World preference --- |
------------------------------------------------------------------------------------*/
CaledonEditor::InspectorPanel::InspectorPanel(SceneDocument& document, EditorSelection& selection, const ProjectPanel& projectPanel, const ModuleSubsystem* pModule, const LayerRegistry* pLayers)
	: m_document{ document }
	, m_selection{ selection }
	, m_projectPanel{ projectPanel }
	, m_pModule{ pModule }
	, m_pLayers{ pLayers }
	, m_showWorldTransform{ false }
	, m_edit{}
	, m_fieldEdit{}
	, m_addFilter{}
	, m_pendingAction{}
{
	LoadSettings();
}

/*---------------------------------------------------------------------------------------------
| --- Draw: Draws the selected objects. Adding and removing Components run after drawing, --- |
| ---       so the Component lists don't change while they are walked                     --- |
---------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::Draw(bool* pIsOpen)
{
	// An edit whose widget is no longer active (it was closed or scrolled away mid-drag) is recorded now
	if (!ImGui::IsAnyItemActive())
	{
		if (m_edit)
			CommitEdit();
		if (m_fieldEdit)
			CommitFieldEdit();
	}

	if (!ImGui::Begin(kWindowName, pIsOpen))
	{
		ImGui::End();
		return;
	}

	Scene* pScene = m_document.GetScene();
	m_selection.Prune(pScene);
	const std::vector<GameObject*> objects = pScene ? m_selection.GetObjects(*pScene) : std::vector<GameObject*>{};
	if (objects.empty())
	{
		ImGui::TextDisabled("Select a GameObject in the Hierarchy.");
		ImGui::End();
		return;
	}

	DrawObjectHeader(objects);
	ImGui::Separator();
	DrawComponents(objects);
	ImGui::Spacing();
	DrawAddComponent(objects);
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
/*---------------------------------------------------------------------------------------------------
| --- DrawObjectHeader: The active flag and name (one object), or the count (several), then tag --- |
| ---                   and layer. Differing values are shown as mixed                          --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::DrawObjectHeader(const std::vector<GameObject*>& objects)
{
	using Field = GameObjectFieldCommand::Field;

	// Active
	std::vector<PropertyValue> actives;
	for (const GameObject* pObject : objects)
		actives.push_back(PropertyValue{ pObject->IsActive() });

	bool isActive = std::get<bool>(actives.front());
	ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, IsMixed(actives));
	if (ImGui::Checkbox("##ObjectActive", &isActive))
	{
		auto pCompound = std::make_unique<CompoundCommand>(isActive ? "Set Active" : "Set Inactive");
		for (std::size_t i = 0; i < objects.size(); ++i)
		{
			if (std::get<bool>(actives[i]) != isActive)
				pCompound->Add(std::make_unique<GameObjectFieldCommand>(objects[i]->GetID(), Field::Active, actives[i], PropertyValue{ isActive }));
		}
		m_document.Execute(std::move(pCompound));
	}
	ImGui::PopItemFlag();
	ImGui::SetItemTooltip("Active: an inactive object (and everything under it) isn't simulated or drawn");

	// Name (one object) or how many
	ImGui::SameLine();
	if (objects.size() == 1)
	{
		std::string name = objects.front()->GetName();
		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool hasChanged = InputString("##Name", name);
		TrackFieldEdit("name", hasChanged, Field::Name, objects, { PropertyValue{ objects.front()->GetName() } }, PropertyValue{ name });
	}
	else
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled("%d objects", static_cast<int>(objects.size()));
	}

	if (!ImGui::BeginTable("##ObjectFields", 2, ImGuiTableFlags_SizingStretchProp))
		return;
	ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.35f);
	ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.65f);

	// Tag
	std::vector<PropertyValue> tags;
	for (const GameObject* pObject : objects)
		tags.push_back(PropertyValue{ pObject->GetTag() });

	BeginRow("Tag", "A label game code can search for");
	std::string tag = std::get<std::string>(tags.front());
	ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, IsMixed(tags));
	const bool hasTagChanged = InputString("##Tag", tag);
	ImGui::PopItemFlag();
	TrackFieldEdit("tag", hasTagChanged, Field::Tag, objects, tags, PropertyValue{ tag });

	// Layer
	std::vector<PropertyValue> layers;
	for (const GameObject* pObject : objects)
		layers.push_back(PropertyValue{ pObject->GetLayer() });

	const auto layerName = [this](int layer)
		{
			const std::string_view name = m_pLayers ? m_pLayers->LayerToName(layer) : std::string_view{};
			return std::to_string(layer) + (name.empty() ? std::string{} : ": " + std::string{ name });
		};

	BeginRow("Layer", "The physics layer (which layers collide is set in the project's physics settings)");
	const bool isLayerMixed = IsMixed(layers);
	const std::string preview = isLayerMixed ? std::string{ "-" } : layerName(std::get<int>(layers.front()));
	if (ImGui::BeginCombo("##Layer", preview.c_str()))
	{
		for (int layer = 0; layer < LayerRegistry::kLayerCount; ++layer)
		{
			const bool isSelected = !isLayerMixed && layer == std::get<int>(layers.front());
			if (ImGui::Selectable(layerName(layer).c_str(), isSelected))
			{
				auto pCompound = std::make_unique<CompoundCommand>("Change Layer");
				for (std::size_t i = 0; i < objects.size(); ++i)
				{
					if (std::get<int>(layers[i]) != layer)
						pCompound->Add(std::make_unique<GameObjectFieldCommand>(objects[i]->GetID(), Field::Layer, layers[i], PropertyValue{ layer }));
				}
				m_document.Execute(std::move(pCompound));
			}
		}
		ImGui::EndCombo();
	}

	ImGui::EndTable();
}

/*--------------------------------------------------------------------------------------------------
| --- DrawComponents: Draws every Component the selected objects all have (matched by type and --- |
| ---                 which one of that type it is), in the first object's order               --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::DrawComponents(const std::vector<GameObject*>& objects)
{
	const ComponentRegistry& registry = m_document.GetRegistry();
	const Scene& scene = *m_document.GetScene();

	std::vector<Component*> primaryComponents;
	for (const auto& pComponent : objects.front()->GetAllComponents())
	{
		if (pComponent && !pComponent->IsPendingDestroy())
			primaryComponents.push_back(pComponent.get());
	}

	for (Component* pPrimary : primaryComponents)
	{
		// The same Component on every selected object, or skip it
		ComponentRef ref = ComponentRef::Of(*pPrimary);
		std::vector<Component*> components;
		for (const GameObject* pObject : objects)
		{
			ref.objectId = pObject->GetID();
			if (Component* pComponent = ref.Resolve(scene))
				components.push_back(pComponent);
		}
		if (components.size() != objects.size())
			continue;

		const std::string idKey = ref.typeName + "#" + std::to_string(ref.occurrence);
		ImGui::PushID(idKey.c_str());

		if (dynamic_cast<Transform*>(pPrimary) != nullptr)
		{
			DrawTransform(components);
		}
		else if (dynamic_cast<MissingComponent*>(pPrimary) != nullptr)
		{
			DrawMissing(components);
		}
		else
		{
			const ComponentTypeDescriptor* pDescriptor = registry.GetDescriptor(ref.typeName);
			const bool isOpen = ImGui::CollapsingHeader((DisplayName(ref.typeName) + "###Header").c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);

			if (ImGui::BeginPopupContextItem("##ComponentMenu"))
			{
				if (ImGui::MenuItem("Remove Component"))
				{
					std::vector<ComponentRef> refs;
					for (const Component* pComponent : components)
						refs.push_back(ComponentRef::Of(*pComponent));

					m_pendingAction = [this, refs]
						{
							auto pCompound = std::make_unique<CompoundCommand>("Remove " + refs.front().typeName);
							for (const ComponentRef& componentRef : refs)
								pCompound->Add(std::make_unique<RemoveComponentCommand>(componentRef));
							m_document.Execute(std::move(pCompound));
						};
				}
				ImGui::EndPopup();
			}

			// The Component's on/off switch, at the right end of its header
			std::vector<PropertyValue> actives;
			for (const Component* pComponent : components)
				actives.push_back(PropertyValue{ pComponent->IsActive() });

			bool isActive = std::get<bool>(actives.front());
			ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - ImGui::GetFrameHeight());
			ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, IsMixed(actives));
			if (ImGui::Checkbox("##ComponentActive", &isActive))
			{
				auto pCompound = std::make_unique<CompoundCommand>((isActive ? "Enable " : "Disable ") + ref.typeName);
				for (std::size_t i = 0; i < components.size(); ++i)
				{
					if (std::get<bool>(actives[i]) != isActive)
						pCompound->Add(std::make_unique<ComponentActiveCommand>(ComponentRef::Of(*components[i]), isActive));
				}
				m_document.Execute(std::move(pCompound));
			}
			ImGui::PopItemFlag();

			if (isOpen && pDescriptor && ImGui::BeginTable("##Properties", 2, ImGuiTableFlags_SizingStretchProp))
			{
				ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.35f);
				ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.65f);
				for (const PropertyDescriptor& property : pDescriptor->properties)
				{
					if (!property.metadata.isHidden)
						DrawProperty(property, components);
				}
				ImGui::EndTable();
			}
			else if (isOpen && !pDescriptor)
			{
				ImGui::TextDisabled("This type has no description, so its properties can't be shown.");
			}
		}

		ImGui::PopID();
	}
}

/*----------------------------------------------------------------------------------------------------
| --- DrawTransform: The Transform, as local values (what files store) or world values. World    --- |
| ---                Position and Rotation are edited through the world setters, but the command --- |
| ---                still records the resulting local values; world Scale is read-only (lossy)  --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::DrawTransform(const std::vector<Component*>& transforms)
{
	const bool isOpen = ImGui::CollapsingHeader("Transform###Header", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);

	const char* spaceLabel = m_showWorldTransform ? "World" : "Local";
	const float buttonWidth = ImGui::CalcTextSize("World").x + ImGui::GetStyle().FramePadding.x * 2.0f;
	ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - buttonWidth);
	if (ImGui::SmallButton(spaceLabel))
	{
		m_showWorldTransform = !m_showWorldTransform;
		SaveSettings();
	}
	ImGui::SetItemTooltip("Showing %s values (scene files always store local ones). Click to switch.", m_showWorldTransform ? "world" : "local");

	if (!isOpen)
		return;

	const ComponentTypeDescriptor* pDescriptor = m_document.GetRegistry().GetDescriptor("Transform");
	if (!pDescriptor || !ImGui::BeginTable("##Properties", 2, ImGuiTableFlags_SizingStretchProp))
		return;
	ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.35f);
	ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.65f);

	if (!m_showWorldTransform)
	{
		for (const PropertyDescriptor& property : pDescriptor->properties)
		{
			if (!property.metadata.isHidden)
				DrawProperty(property, transforms);
		}
		ImGui::EndTable();
		return;
	}

	const PropertyDescriptor* pPosition = pDescriptor->FindProperty("Position");
	const PropertyDescriptor* pRotation = pDescriptor->FindProperty("Rotation");

	// World Position
	if (pPosition)
	{
		std::vector<PropertyValue> world;
		std::vector<PropertyValue> before;
		for (Component* pComponent : transforms)
		{
			world.push_back(PropertyValue{ static_cast<Transform*>(pComponent)->GetPosition() });
			before.push_back(pPosition->Get(*pComponent));
		}

		Vector2f value = std::get<Vector2f>(world.front());
		BeginRow("Position", "World position (the parent's pose is applied)");
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, IsMixed(world));
		const bool hasChanged = ImGui::DragFloat2("##WorldPosition", &value.x, 1.0f);
		ImGui::PopItemFlag();
		TrackEdit(KeyOf(*transforms.front(), "WorldPosition"), hasChanged, *pPosition, transforms, before,
			[value](Component& component) { static_cast<Transform&>(component).SetPosition(value); });
	}

	// World Rotation
	if (pRotation)
	{
		std::vector<PropertyValue> world;
		std::vector<PropertyValue> before;
		for (Component* pComponent : transforms)
		{
			world.push_back(PropertyValue{ static_cast<Transform*>(pComponent)->GetRotation() });
			before.push_back(pRotation->Get(*pComponent));
		}

		float value = std::get<float>(world.front());
		BeginRow("Rotation", "World rotation in degrees");
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, IsMixed(world));
		const bool hasChanged = ImGui::DragFloat("##WorldRotation", &value, 1.0f);
		ImGui::PopItemFlag();
		TrackEdit(KeyOf(*transforms.front(), "WorldRotation"), hasChanged, *pRotation, transforms, before,
			[value](Component& component) { static_cast<Transform&>(component).SetRotation(value); });
	}

	// World Scale: read-only, because under a rotated parent it can't be set exactly
	std::vector<PropertyValue> scales;
	for (const Component* pComponent : transforms)
		scales.push_back(PropertyValue{ static_cast<const Transform*>(pComponent)->GetScale() });

	Vector2f scale = std::get<Vector2f>(scales.front());
	BeginRow("Scale", "World (lossy) scale: read-only. Switch to Local to edit the scale");
	ImGui::BeginDisabled();
	ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, IsMixed(scales));
	ImGui::DragFloat2("##WorldScale", &scale.x);
	ImGui::PopItemFlag();
	ImGui::EndDisabled();

	ImGui::EndTable();
}

/*----------------------------------------------------------------------------------------------------
| --- DrawMissing: A Component whose type isn't registered: "Missing: <Type>", why (the module's --- |
| ---              load failure, when there is one), and Remove. Its values are kept and saved   --- |
| ---              back unchanged                                                                --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::DrawMissing(const std::vector<Component*>& components)
{
	const auto* pMissing = static_cast<const MissingComponent*>(components.front());

	ImGui::PushStyleColor(ImGuiCol_Text, kMissingColor);
	const bool isOpen = ImGui::CollapsingHeader(("Missing: " + pMissing->GetOriginalTypeName() + "###Header").c_str(), ImGuiTreeNodeFlags_DefaultOpen);
	ImGui::PopStyleColor();
	if (!isOpen)
		return;

	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("'%s' isn't a registered component type, so its values are kept exactly as they were and saved back unchanged.", pMissing->GetOriginalTypeName().c_str());

	const ModuleStatus status = m_pModule ? m_pModule->GetStatus() : ModuleStatus::NotConfigured;
	if (status == ModuleStatus::Missing || status == ModuleStatus::Failed)
		ImGui::TextColored(kMissingColor, "The game module didn't load (%s): %s", ToString(status), m_pModule->GetFailureReason().message.c_str());
	else if (status == ModuleStatus::Loaded)
		ImGui::TextDisabled("The game module loaded, but doesn't register this type (renamed or removed?).");
	else
		ImGui::TextDisabled("The project has no game module.");
	ImGui::PopTextWrapPos();

	if (ImGui::Button("Remove"))
	{
		std::vector<ComponentRef> refs;
		for (const Component* pComponent : components)
			refs.push_back(ComponentRef::Of(*pComponent));

		m_pendingAction = [this, refs]
			{
				auto pCompound = std::make_unique<CompoundCommand>("Remove Missing Component");
				for (const ComponentRef& ref : refs)
					pCompound->Add(std::make_unique<RemoveComponentCommand>(ref));
				m_document.Execute(std::move(pCompound));
			};
	}
}

/*---------------------------------------------------------------------------------------------------
| --- DrawProperty: One property's label and widget, chosen by its PropertyType. Read-only ones --- |
| ---               (and ones whose EnabledWhen is false) are greyed out; differing values are  --- |
| ---               shown as mixed. Drags and typing are tracked as one edit; clicks, menus and --- |
| ---               drops apply at once                                                         --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::DrawProperty(const PropertyDescriptor& property, const std::vector<Component*>& components)
{
	std::vector<PropertyValue> values;
	for (const Component* pComponent : components)
		values.push_back(property.Get(*pComponent));

	const bool isMixed = IsMixed(values);
	const bool isEnabled = !property.IsReadOnly() && std::all_of(components.begin(), components.end(),
		[&property](const Component* pComponent) { return !property.metadata.enabledWhen || property.metadata.enabledWhen(*pComponent); });

	const std::string id = "##" + property.name;
	const std::string key = KeyOf(*components.front(), property.name);
	const PropertyMetadata& metadata = property.metadata;
	const float minimum = metadata.min.value_or(0.0f);
	const float maximum = metadata.max.value_or(0.0f);				// min == max == 0 means no limits to ImGui's drags

	BeginRow(property.GetDisplayName(), metadata.tooltip);
	ImGui::PushID(property.name.c_str());
	ImGui::BeginDisabled(!isEnabled);
	ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, isMixed);

	switch (property.type)
	{
	case PropertyType::Bool:
	{
		bool value = std::get<bool>(values.front());
		if (ImGui::Checkbox(id.c_str(), &value))
			ApplyNow(property, components, PropertyValue{ value });
		break;
	}

	case PropertyType::Int:
	{
		int value = std::get<int>(values.front());
		const bool hasChanged = ImGui::DragInt(id.c_str(), &value, metadata.step.value_or(1.0f), static_cast<int>(minimum), static_cast<int>(maximum));
		TrackEdit(key, hasChanged, property, components, values, [&property, value](Component& component) { property.Set(component, PropertyValue{ value }); });
		break;
	}

	case PropertyType::Float:
	{
		float value = std::get<float>(values.front());
		const bool hasChanged = ImGui::DragFloat(id.c_str(), &value, metadata.step.value_or(0.1f), minimum, maximum, "%.3f");
		TrackEdit(key, hasChanged, property, components, values, [&property, value](Component& component) { property.Set(component, PropertyValue{ value }); });
		break;
	}

	case PropertyType::Vector2:
	{
		Vector2f value = std::get<Vector2f>(values.front());
		const bool hasChanged = ImGui::DragFloat2(id.c_str(), &value.x, metadata.step.value_or(0.1f), minimum, maximum, "%.3f");
		TrackEdit(key, hasChanged, property, components, values, [&property, value](Component& component) { property.Set(component, PropertyValue{ value }); });
		break;
	}

	case PropertyType::Color:
	{
		float channels[4];
		ToFloats(std::get<Color>(values.front()), channels);
		const bool hasChanged = ImGui::ColorEdit4(id.c_str(), channels, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_AlphaBar);
		const Color value = FromFloats(channels);
		TrackEdit(key, hasChanged, property, components, values, [&property, value](Component& component) { property.Set(component, PropertyValue{ value }); });
		break;
	}

	case PropertyType::String:
	{
		std::string value = std::get<std::string>(values.front());
		const bool hasChanged = InputString(id.c_str(), value);
		TrackEdit(key, hasChanged, property, components, values, [&property, value](Component& component) { property.Set(component, PropertyValue{ value }); });
		break;
	}

	case PropertyType::Enum:
	{
		const int current = std::get<int>(values.front());
		const std::string preview = isMixed ? std::string{ "-" } : std::string{ property.GetEnumName(current) };
		if (ImGui::BeginCombo(id.c_str(), preview.c_str()))
		{
			for (const EnumOption& option : metadata.enumOptions)
			{
				if (ImGui::Selectable(option.name.c_str(), !isMixed && option.value == current))
					ApplyNow(property, components, PropertyValue{ option.value });
			}
			ImGui::EndCombo();
		}
		break;
	}

	case PropertyType::AssetPath:
	{
		// A text field, a drop target for files dragged from the Project panel, and a picker of matching files
		const float pickerWidth = ImGui::GetFrameHeight();
		std::string value = std::get<std::string>(values.front());
		ImGui::SetNextItemWidth(-(pickerWidth + ImGui::GetStyle().ItemInnerSpacing.x));
		const bool hasChanged = InputString(id.c_str(), value);
		TrackEdit(key, hasChanged, property, components, values, [&property, value](Component& component) { property.Set(component, PropertyValue{ value }); });

		const auto accepts = [&metadata](const AssetPath& path)
			{
				return metadata.assetExtensions.empty() || std::any_of(metadata.assetExtensions.begin(), metadata.assetExtensions.end(),
					[&path](const std::string& extension) { return path.HasExtension(extension); });
			};

		if (ImGui::BeginDragDropTarget())
		{
			const ImGuiPayload* pPeek = ImGui::GetDragDropPayload();
			const bool isAccepted = pPeek && pPeek->IsDataType(ProjectPanel::kDragPayload) && accepts(AssetPath{ static_cast<const char*>(pPeek->Data) });
			if (isAccepted)
			{
				if (const ImGuiPayload* pPayload = ImGui::AcceptDragDropPayload(ProjectPanel::kDragPayload))
					ApplyNow(property, components, PropertyValue{ std::string{ static_cast<const char*>(pPayload->Data) } });
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		if (ImGui::Button("...", ImVec2(pickerWidth, 0.0f)))
			ImGui::OpenPopup("##AssetPicker");
		if (ImGui::BeginPopup("##AssetPicker"))
		{
			if (ImGui::Selectable("(none)"))
				ApplyNow(property, components, PropertyValue{ std::string{} });
			for (const AssetPath& file : m_projectPanel.FindFiles(metadata.assetExtensions))
			{
				if (ImGui::Selectable(file.GetString().c_str(), !isMixed && AssetPath{ value } == file))
					ApplyNow(property, components, PropertyValue{ file.GetString() });
			}
			ImGui::EndPopup();
		}

		// A missing file keeps its path and reconnects when the file comes back
		std::error_code error;
		const AssetPath path{ value };
		if (!isMixed && !path.IsEmpty() && !std::filesystem::exists(m_document.GetProject().Resolve(path), error))
			ImGui::TextColored(kMissingColor, "Missing: %s", path.GetString().c_str());
		break;
	}
	}

	ImGui::PopItemFlag();
	ImGui::EndDisabled();
	ImGui::PopID();
}

/*--------------------------------------------------------------------------------------------------
| --- DrawAddComponent: The Add Component button. Its menu lists the registered types by       --- |
| ---                   category (filtered by the search text); a type that allows only one is --- |
| ---                   added only to the selected objects that don't have it yet              --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::DrawAddComponent(const std::vector<GameObject*>& objects)
{
	if (ImGui::Button("Add Component", ImVec2(-FLT_MIN, 0.0f)))
	{
		m_addFilter[0] = '\0';
		ImGui::OpenPopup("##AddComponent");
	}

	if (!ImGui::BeginPopup("##AddComponent"))
		return;

	if (ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::InputTextWithHint("##Filter", "Search", m_addFilter, sizeof(m_addFilter));

	const auto lower = [](std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		};
	const std::string filter = lower(m_addFilter);

	std::string category;
	for (const ComponentTypeDescriptor* pDescriptor : m_document.GetRegistry().GetDescriptors())
	{
		if (!pDescriptor->CanBeAdded() || (!filter.empty() && lower(pDescriptor->name).find(filter) == std::string::npos))
			continue;

		std::vector<std::uint64_t> targets;
		for (const GameObject* pObject : objects)
		{
			const bool hasOne = std::any_of(pObject->GetAllComponents().begin(), pObject->GetAllComponents().end(),
				[pDescriptor](const std::unique_ptr<Component>& p) { return p && !p->IsPendingDestroy() && p->GetTypeName() == pDescriptor->name; });
			if (pDescriptor->allowMultiple || !hasOne)
				targets.push_back(pObject->GetID());
		}
		if (targets.empty())
			continue;

		if (pDescriptor->category != category)
		{
			category = pDescriptor->category;
			ImGui::SeparatorText(category.empty() ? "Other" : category.c_str());
		}

		if (ImGui::Selectable(DisplayName(pDescriptor->name).c_str()))
		{
			const std::string typeName = pDescriptor->name;
			m_pendingAction = [this, targets, typeName]
				{
					auto pCompound = std::make_unique<CompoundCommand>("Add " + typeName);
					for (std::uint64_t id : targets)
						pCompound->Add(std::make_unique<AddComponentCommand>(id, typeName));
					m_document.Execute(std::move(pCompound));
				};
			ImGui::CloseCurrentPopup();
		}
	}
	ImGui::EndPopup();
}

/*--------------------------------------------------------------------------------------------------
| --- TrackEdit: The drag protocol. On a widget's first change the old values are kept; each   --- |
| ---            change is applied live; the edit becomes one command when the widget lets go  --- |
| ---            (IsItemDeactivatedAfterEdit), or at once for a change made without holding it --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::TrackEdit(const std::string& key, bool hasChanged, const PropertyDescriptor& property, const std::vector<Component*>& components,
	const std::vector<PropertyValue>& before, const std::function<void(Component&)>& applyLive)
{
	if (hasChanged)
	{
		if (m_edit && m_edit->key != key)
			CommitEdit();

		if (!m_edit)
		{
			PendingEdit edit;
			edit.key = key;
			edit.property = property.name;
			edit.oldValues = before;
			for (const Component* pComponent : components)
				edit.components.push_back(ComponentRef::Of(*pComponent));
			m_edit = std::move(edit);
		}

		for (Component* pComponent : components)
			applyLive(*pComponent);

		if (!ImGui::IsItemActive())
			CommitEdit();
	}

	if (m_edit && m_edit->key == key && ImGui::IsItemDeactivatedAfterEdit())
		CommitEdit();
}

/*----------------------------------------------------------------------------------------------------
| --- CommitEdit: Records the edit in progress (already applied) as one command, from each       --- |
| ---             Component's old value to its value now; nothing is recorded if nothing changed --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::CommitEdit()
{
	if (!m_edit)
		return;

	PendingEdit edit = std::move(*m_edit);
	m_edit.reset();

	Scene* pScene = m_document.GetScene();
	if (!pScene)
		return;

	const ComponentTypeDescriptor* pDescriptor = edit.components.empty() ? nullptr : m_document.GetRegistry().GetDescriptor(edit.components.front().typeName);
	const PropertyDescriptor* pProperty = pDescriptor ? pDescriptor->FindProperty(edit.property) : nullptr;
	if (!pProperty)
		return;

	auto pCompound = std::make_unique<CompoundCommand>("Change " + pProperty->GetDisplayName());
	for (std::size_t i = 0; i < edit.components.size(); ++i)
	{
		const Component* pComponent = edit.components[i].Resolve(*pScene);
		if (!pComponent)
			continue;

		PropertyValue now = pProperty->Get(*pComponent);
		if (!(now == edit.oldValues[i]))
			pCompound->Add(std::make_unique<PropertyCommand>(edit.components[i], edit.property, edit.oldValues[i], std::move(now)));
	}

	if (!pCompound->IsEmpty())
		m_document.PushApplied(std::move(pCompound));
}

/*----------------------------------------------------------------------------------------------
| --- TrackFieldEdit: The same protocol for a GameObject's name or tag (typed, so recorded --- |
| ---                 when the field lets go)                                              --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::TrackFieldEdit(const std::string& key, bool hasChanged, GameObjectFieldCommand::Field field, const std::vector<GameObject*>& objects,
	const std::vector<PropertyValue>& before, const PropertyValue& newValue)
{
	if (hasChanged)
	{
		if (m_fieldEdit && m_fieldEdit->key != key)
			CommitFieldEdit();

		if (!m_fieldEdit)
		{
			PendingFieldEdit edit;
			edit.key = key;
			edit.field = field;
			for (std::size_t i = 0; i < objects.size(); ++i)
			{
				edit.objects.push_back(objects[i]->GetID());
				edit.oldValues.push_back(i < before.size() ? before[i] : before.front());
			}
			m_fieldEdit = std::move(edit);
		}

		for (GameObject* pObject : objects)
		{
			if (field == GameObjectFieldCommand::Field::Name)
				pObject->SetName(std::get<std::string>(newValue));
			else if (field == GameObjectFieldCommand::Field::Tag)
				pObject->SetTag(std::get<std::string>(newValue));
		}

		if (!ImGui::IsItemActive())
			CommitFieldEdit();
	}

	if (m_fieldEdit && m_fieldEdit->key == key && ImGui::IsItemDeactivatedAfterEdit())
		CommitFieldEdit();
}

/*----------------------------------------------------------------------------------
| --- CommitFieldEdit: Records the name or tag edit in progress as one command --- |
----------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::CommitFieldEdit()
{
	if (!m_fieldEdit)
		return;

	PendingFieldEdit edit = std::move(*m_fieldEdit);
	m_fieldEdit.reset();

	Scene* pScene = m_document.GetScene();
	if (!pScene)
		return;

	auto pCompound = std::make_unique<CompoundCommand>(edit.field == GameObjectFieldCommand::Field::Name ? "Rename" : "Change Tag");
	for (std::size_t i = 0; i < edit.objects.size(); ++i)
	{
		const GameObject* pObject = pScene->FindGameObject(edit.objects[i]);
		if (!pObject)
			continue;

		const PropertyValue now{ edit.field == GameObjectFieldCommand::Field::Name ? pObject->GetName() : pObject->GetTag() };
		if (!(now == edit.oldValues[i]))
			pCompound->Add(std::make_unique<GameObjectFieldCommand>(edit.objects[i], edit.field, edit.oldValues[i], now));
	}

	if (!pCompound->IsEmpty())
		m_document.PushApplied(std::move(pCompound));
}

/*----------------------------------------------------------------------------------------------
| --- ApplyNow: Sets a value on every Component as one command (a click, a menu or a drop) --- |
----------------------------------------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::ApplyNow(const PropertyDescriptor& property, const std::vector<Component*>& components, const PropertyValue& value)
{
	auto pCompound = std::make_unique<CompoundCommand>("Change " + property.GetDisplayName());
	for (const Component* pComponent : components)
	{
		PropertyValue old = property.Get(*pComponent);
		if (!(old == value))
			pCompound->Add(std::make_unique<PropertyCommand>(ComponentRef::Of(*pComponent), property.name, std::move(old), value));
	}

	if (!pCompound->IsEmpty())
		m_document.Execute(std::move(pCompound));
}

/*----------------------------------------------------------------
| --- LoadSettings: Reads the Transform's Local/World choice --- |
----------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::LoadSettings()
{
	const Json settings = EditorSettings::Load(m_document.GetProject(), "inspector");
	m_showWorldTransform = settings.contains("transformSpace") && settings["transformSpace"].is_string() && settings["transformSpace"].get<std::string>() == "World";
}

/*-----------------------------------------------------------------
| --- SaveSettings: Writes the Transform's Local/World choice --- |
-----------------------------------------------------------------*/
void CaledonEditor::InspectorPanel::SaveSettings() const
{
	Json settings = Json::object();
	settings["transformSpace"] = m_showWorldTransform ? "World" : "Local";
	EditorSettings::Save(m_document.GetProject(), "inspector", std::move(settings));
}
