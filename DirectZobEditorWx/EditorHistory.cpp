#include "EditorHistory.h"
#include "../DirectZobEngine/DirectZob.h"
#include "../DirectZobEngine/Managers/LightManager.h"
#include "../DirectZobEngine/Rendering/ZobVector3.h"
#include "../DirectZobEngine/ZobPhysic/ZobPhysicComponent.h"
#include "../DirectZobEngine/Components/GraphicComponents/ZobComponentMesh.h"
#include "../DirectZobEngine/Mesh.h"
#include "../DirectZobEngine/Managers/ZobObjectManager.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr size_t MaxActions = 100;
constexpr size_t MaxBytes = 64 * 1024 * 1024;

size_t ValueBytes(const EditorHistory::Value& value)
{
	if (const auto* string = std::get_if<std::string>(&value))
		return string->capacity() + 1;
	if (const auto* visibility = std::get_if<EditorHistory::VisibilityValue>(&value))
		return visibility->meshes.capacity() * sizeof(EditorHistory::MeshVisibility);
	if (const auto* parent = std::get_if<EditorHistory::ParentValue>(&value))
		return (parent->children.capacity() + parent->otherChildren.capacity()) * sizeof(zobId);
	return 0;
}

EditorHistory::TransformValue ReadTransform(const ZobObject* object)
{
	const auto transform = object->GetPhysicComponent()->GetLocalTransform();
	const auto& position = transform.getPosition();
	const auto& rotation = transform.getOrientation();
	const auto scale = object->GetPhysicComponent()->GetLocalScale();
	return {position.x, position.y, position.z, rotation.x, rotation.y, rotation.z, rotation.w,
		scale.x, scale.y, scale.z};
}

void WriteTransform(ZobObject* object, const EditorHistory::TransformValue& transform)
{
	auto* physics = object->GetPhysicComponentNoConst();
	physics->SetLocalScale(transform.sx, transform.sy, transform.sz);
	physics->SetLocalTransform(reactphysics3d::Transform(
		reactphysics3d::Vector3(transform.x, transform.y, transform.z),
		reactphysics3d::Quaternion(transform.qx, transform.qy, transform.qz, transform.qw)));
}

std::vector<zobId> SceneChildren(const ZobObject* object)
{
	std::vector<zobId> children;
	for (const auto* child : *object->GetChildren())
	{
		if (!child->IsEditorObject())
			children.push_back(child->GetIdValue());
	}
	return children;
}

zobId ParentId(const ZobObject* object)
{
	return object == DirectZob::GetInstance()->GetZobObjectManager()->GetRootObject() ? 0 : object->GetIdValue();
}

ZobObject* FindParent(zobId id)
{
	return id ? ZobEntity::GetEntity<ZobObject>(id) :
		DirectZob::GetInstance()->GetZobObjectManager()->GetRootObject();
}

std::optional<size_t> FindVariable(const ZobVariablesExposer* exposer,
	const ZobVariablesExposer::wrapperData& variable)
{
	if (!exposer)
		return std::nullopt;
	const auto& variables = *exposer->GetWrappedVariables();
	for (size_t i = 0; i < variables.size(); ++i)
	{
		if (&variables[i] == &variable)
			return i;
	}
	return std::nullopt;
}

bool ReferencesEntity(const ZobVariablesExposer* exposer, const ZobEntity* target)
{
	if (!exposer)
		return false;
	for (const auto& variable : *exposer->GetWrappedVariables())
	{
		if (variable.type == ZobVariablesExposer::eWrapperType_zobEntity &&
			variable.ptr && variable.getEntity && variable.getEntity(variable.ptr) == target)
			return true;
	}
	return false;
}

bool HasExternalReferences(const ZobEntity* target)
{
	auto* engine = DirectZob::GetInstance();
	if (ReferencesEntity(engine->GetEngine()->GetVariablesExposer(), target) ||
		ReferencesEntity(engine->GetLightManager()->GetVariablesExposer(), target))
		return true;
	for (auto* entity : ZobEntity::GetAllEntities())
	{
		if (entity != target && ReferencesEntity(entity->GetVariablesExposer(), target))
			return true;
	}
	return false;
}

bool HasMarkedObjects()
{
	for (auto* entity : ZobEntity::GetAllEntities())
	{
		auto* object = dynamic_cast<ZobObject*>(entity);
		if (object && object->IsMarkedForDeletion())
			return true;
	}
	return false;
}

bool HasStandardObjectVariables(const ZobVariablesExposer* exposer)
{
	using Type = ZobVariablesExposer;
	const std::pair<const char*, Type::eWrapperType> expected[] = {
		{"GUID", Type::eWrapperType_zobId}, {"Name", Type::eWrapperType_string},
		{"Local", Type::eWrapperType_startGroup}, {"Position", Type::eWrapperType_ZobVector3},
		{"Rotation", Type::eWrapperType_ZobVector3}, {"Scale", Type::eWrapperType_ZobVector3},
		{"Quaternion", Type::eWrapperType_ZobVector3}, {"end", Type::eWrapperType_endGroup},
		{"World", Type::eWrapperType_startGroup}, {"WPosition", Type::eWrapperType_ZobVector3},
		{"WRotation", Type::eWrapperType_ZobVector3}, {"WScale", Type::eWrapperType_ZobVector3},
		{"end", Type::eWrapperType_endGroup}, {"Physic", Type::eWrapperType_startGroup},
		{"Body type", Type::eWrapperType_enum}, {"Active", Type::eWrapperType_bool},
		{"Mass", Type::eWrapperType_float}, {"end", Type::eWrapperType_endGroup}
	};
	if (!exposer || exposer->GetWrappedVariables()->size() != sizeof(expected) / sizeof(expected[0]))
		return false;
	for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
	{
		const auto& variable = exposer->GetWrappedVariables()->at(i);
		if (variable.name != expected[i].first || variable.type != expected[i].second)
			return false;
	}
	return true;
}

bool IsFiniteTransform(const EditorHistory::TransformValue& value)
{
	return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) &&
		std::isfinite(value.qx) && std::isfinite(value.qy) && std::isfinite(value.qz) &&
		std::isfinite(value.qw) && std::isfinite(value.sx) && std::isfinite(value.sy) &&
		std::isfinite(value.sz) &&
		(value.qx != 0 || value.qy != 0 || value.qz != 0 || value.qw != 0);
}

void SetSceneChildOrder(ZobObject* parent, const std::vector<zobId>& order)
{
	if (SceneChildren(parent) == order)
		return;
	const auto children = *parent->GetChildren();
	for (auto* child : children)
	{
		if (!child->IsEditorObject())
			parent->RemoveChildReference(child);
	}
	for (zobId id : order)
		parent->AddChildReference(ZobEntity::GetEntity<ZobObject>(id));
}
}

std::optional<EditorHistory::Value> EditorHistory::Read(const ZobVariablesExposer::wrapperData& variable)
{
	if (!variable.ptr)
		return std::nullopt;
	using Type = ZobVariablesExposer;
	switch (variable.type)
	{
	case Type::eWrapperType_int:
	case Type::eWrapperType_enum:
		return *static_cast<const int*>(variable.ptr);
	case Type::eWrapperType_uint:
		return *static_cast<const uint*>(variable.ptr);
	case Type::eWrapperType_float:
		return *static_cast<const float*>(variable.ptr);
	case Type::eWrapperType_bool:
		return *static_cast<const bool*>(variable.ptr);
	case Type::eWrapperType_string:
		return *static_cast<const std::string*>(variable.ptr);
	case Type::eWrapperType_ZobVector3:
	{
		const auto& v = *static_cast<const ZobVector3*>(variable.ptr);
		return VectorValue{v.x, v.y, v.z, v.w};
	}
	case Type::eWrapperType_zobColor:
	{
		const auto& color = *static_cast<const ZobColor*>(variable.ptr);
		return ColorValue{color.GetAlpha(), color.GetRed(), color.GetGreen(), color.GetBlue()};
	}
	case Type::eWrapperType_zobEntity:
	{
		if (!variable.getEntity || !variable.setEntity)
			return std::nullopt;
		const auto* entity = variable.getEntity(variable.ptr);
		return ReferenceValue{entity ? entity->GetIdValue() : 0};
	}
	default:
		return std::nullopt;
	}
}

std::optional<EditorHistory::Property> EditorHistory::Capture(const ZobVariablesExposer::wrapperData& variable) const
{
	auto value = Read(variable);
	if (!value)
		return std::nullopt;
	auto* engine = DirectZob::GetInstance();
	Property::Owner owner = Property::Owner::Entity;
	const ZobVariablesExposer* exposer = nullptr;
	if (variable.id)
	{
		auto* entity = ZobEntity::GetEntity<ZobEntity>(variable.id);
		exposer = entity ? entity->GetVariablesExposer() : nullptr;
	}
	else
	{
		exposer = engine->GetEngine()->GetVariablesExposer();
		owner = Property::Owner::Engine;
		if (!FindVariable(exposer, variable))
		{
			exposer = engine->GetLightManager()->GetVariablesExposer();
			owner = Property::Owner::Scene;
		}
	}
	auto index = FindVariable(exposer, variable);
	if (!index)
		return std::nullopt;
	return Property{owner, variable.id, *index, variable.type, variable.name, std::move(*value)};
}

std::optional<EditorHistory::Property> EditorHistory::CaptureTransform(zobId id) const
{
	Property property{Property::Owner::Transform, id, 0,
		ZobVariablesExposer::eWrapperType_unset, "Transform", 0};
	auto value = ReadProperty(property);
	if (!value)
		return std::nullopt;
	property.value = std::move(*value);
	return property;
}

std::optional<EditorHistory::Property> EditorHistory::CaptureVisibility(zobId id) const
{
	Property property{Property::Owner::Visibility, id, 0,
		ZobVariablesExposer::eWrapperType_unset, "Visibility", 0};
	auto value = ReadProperty(property);
	if (!value)
		return std::nullopt;
	property.value = std::move(*value);
	return property;
}

std::optional<EditorHistory::Property> EditorHistory::CaptureParent(zobId id, zobId otherParentId) const
{
	auto* object = ZobEntity::GetEntity<ZobObject>(id);
	auto* other = ZobEntity::GetEntity<ZobObject>(otherParentId);
	if (!object || !object->GetParent() || !other)
		return std::nullopt;
	Property property{Property::Owner::Parent, id, 0,
		ZobVariablesExposer::eWrapperType_unset, "Parent",
		ParentValue{ParentId(object->GetParent()), ReadTransform(object), {}, ParentId(other), {}}};
	auto value = ReadProperty(property);
	if (!value)
		return std::nullopt;
	property.value = std::move(*value);
	return property;
}

std::optional<EditorHistory::Value> EditorHistory::ReadProperty(const Property& property) const
{
	if (property.owner != Property::Owner::Transform && property.owner != Property::Owner::Visibility &&
		property.owner != Property::Owner::Parent)
	{
		const auto* variable = Resolve(property);
		return variable ? Read(*variable) : std::nullopt;
	}
	auto* object = ZobEntity::GetEntity<ZobObject>(property.id);
	if (!object || object->IsEditorObject() || object->IsMarkedForDeletion())
		return std::nullopt;
	if (property.owner == Property::Owner::Parent)
	{
		const auto* parent = object->GetParent();
		if (!parent || parent->IsEditorObject() || parent->IsMarkedForDeletion())
			return std::nullopt;
		const auto* initial = std::get_if<ParentValue>(&property.value);
		if (!initial)
			return std::nullopt;
		const zobId id = ParentId(parent);
		if (id != initial->id && id != initial->otherId)
			return std::nullopt;
		const zobId otherId = id == initial->id ? initial->otherId : initial->id;
		const auto* other = FindParent(otherId);
		if (!other || other->IsEditorObject() || other->IsMarkedForDeletion())
			return std::nullopt;
		return ParentValue{id, ReadTransform(object), SceneChildren(parent), otherId, SceneChildren(other)};
	}
	if (property.owner == Property::Owner::Visibility)
	{
		VisibilityValue value{object->IsVisible(), {}};
		for (const auto* component : object->GetComponents<ZobComponentMesh>())
		{
			if (const auto* mesh = component->GetMesh())
				value.meshes.push_back({component->GetIdValue(), mesh->IsVisible()});
		}
		return value;
	}
	return ReadTransform(object);
}

bool EditorHistory::WriteProperty(const Property& property, const Value& value) const
{
	if (property.owner != Property::Owner::Transform && property.owner != Property::Owner::Visibility &&
		property.owner != Property::Owner::Parent)
	{
		const auto* variable = Resolve(property);
		return variable && Write(*variable, value);
	}
	auto* object = ZobEntity::GetEntity<ZobObject>(property.id);
	if (!object || object->IsEditorObject() || object->IsMarkedForDeletion())
		return false;
	if (property.owner == Property::Owner::Parent)
	{
		const auto* saved = std::get_if<ParentValue>(&value);
		auto* current = object->GetParent();
		auto* parent = saved ? FindParent(saved->id) : nullptr;
		if (!saved || !parent || parent->IsEditorObject() || parent->IsMarkedForDeletion() ||
			!current || current == parent || ParentId(current) != saved->otherId || object->HasChild(parent))
			return false;
		const auto scale = parent->GetPhysicComponent()->GetWorldScale();
		if (!std::isfinite(scale.x) || !std::isfinite(scale.y) || !std::isfinite(scale.z) ||
			scale.x == 0 || scale.y == 0 || scale.z == 0)
			return false;
		if (std::count(current->GetChildren()->begin(), current->GetChildren()->end(), object) != 1 ||
			std::count(parent->GetChildren()->begin(), parent->GetChildren()->end(), object) != 0 ||
			std::count(saved->children.begin(), saved->children.end(), property.id) != 1)
			return false;
		auto targetChildren = SceneChildren(parent);
		targetChildren.push_back(property.id);
		auto currentChildren = SceneChildren(current);
		currentChildren.erase(std::find(currentChildren.begin(), currentChildren.end(), property.id));
		auto targetSaved = saved->children;
		auto currentSaved = saved->otherChildren;
		std::sort(targetChildren.begin(), targetChildren.end());
		std::sort(targetSaved.begin(), targetSaved.end());
		std::sort(currentChildren.begin(), currentChildren.end());
		std::sort(currentSaved.begin(), currentSaved.end());
		if (targetChildren != targetSaved || currentChildren != currentSaved ||
			std::adjacent_find(targetSaved.begin(), targetSaved.end()) != targetSaved.end() ||
			std::adjacent_find(currentSaved.begin(), currentSaved.end()) != currentSaved.end())
			return false;
		std::vector<ZobObject*> targetOrder;
		std::vector<ZobObject*> currentOrder;
		for (zobId id : saved->children)
		{
			auto* child = ZobEntity::GetEntity<ZobObject>(id);
			if (!child || (child != object && child->GetParent() != parent))
				return false;
			targetOrder.push_back(child);
		}
		for (zobId id : saved->otherChildren)
		{
			auto* child = ZobEntity::GetEntity<ZobObject>(id);
			if (!child || child->GetParent() != current)
				return false;
			currentOrder.push_back(child);
		}
		object->SetParent(parent);
		if (object->GetParent() != parent)
			return false;
		for (auto* child : targetOrder)
			parent->RemoveChildReference(child);
		for (auto* child : targetOrder)
			parent->AddChildReference(child);
		for (auto* child : currentOrder)
			current->RemoveChildReference(child);
		for (auto* child : currentOrder)
			current->AddChildReference(child);
		WriteTransform(object, saved->transform);
		return true;
	}
	if (property.owner == Property::Owner::Visibility)
	{
		const auto* visibility = std::get_if<VisibilityValue>(&value);
		if (!visibility)
			return false;
		const auto components = object->GetComponents<ZobComponentMesh>();
		size_t meshCount = 0;
		for (const auto* component : components)
			meshCount += component->GetMesh() != nullptr;
		if (meshCount != visibility->meshes.size())
			return false;
		for (const auto& saved : visibility->meshes)
		{
			auto* component = ZobEntity::GetEntity<ZobComponentMesh>(saved.id);
			if (!component || component->GetZobObject() != object || !component->GetMesh())
				return false;
			for (const auto& other : visibility->meshes)
			{
				auto* otherComponent = ZobEntity::GetEntity<ZobComponentMesh>(other.id);
				if (!otherComponent || !otherComponent->GetMesh())
					return false;
				if (component->GetMesh() == otherComponent->GetMesh() && saved.visible != other.visible)
					return false;
			}
		}
		object->SetVisible(visibility->visible, false);
		for (const auto& saved : visibility->meshes)
			ZobEntity::GetEntity<ZobComponentMesh>(saved.id)->SetVisible(saved.visible);
		return true;
	}
	const auto* transform = std::get_if<TransformValue>(&value);
	if (!transform)
		return false;
	WriteTransform(object, *transform);
	return true;
}

const ZobVariablesExposer::wrapperData* EditorHistory::Resolve(const Property& property) const
{
	auto* engine = DirectZob::GetInstance();
	const ZobVariablesExposer* exposer = nullptr;
	if (property.owner == Property::Owner::Entity)
	{
		auto* entity = ZobEntity::GetEntity<ZobEntity>(property.id);
		exposer = entity ? entity->GetVariablesExposer() : nullptr;
	}
	else if (property.owner == Property::Owner::Engine)
		exposer = engine->GetEngine()->GetVariablesExposer();
	else
		exposer = engine->GetLightManager()->GetVariablesExposer();
	if (!exposer || property.index >= exposer->GetWrappedVariables()->size())
		return nullptr;
	const auto& variable = exposer->GetWrappedVariables()->at(property.index);
	if (variable.type != property.type || variable.name != property.name || !variable.ptr || variable.bReadOnly)
		return nullptr;
	return &variable;
}

bool EditorHistory::Write(const ZobVariablesExposer::wrapperData& variable, const Value& value)
{
	using Type = ZobVariablesExposer;
	switch (variable.type)
	{
	case Type::eWrapperType_int:
	case Type::eWrapperType_enum:
		*static_cast<int*>(variable.ptr) = std::get<int>(value);
		break;
	case Type::eWrapperType_uint:
		*static_cast<uint*>(variable.ptr) = std::get<uint>(value);
		break;
	case Type::eWrapperType_float:
		*static_cast<float*>(variable.ptr) = std::get<float>(value);
		break;
	case Type::eWrapperType_bool:
		*static_cast<bool*>(variable.ptr) = std::get<bool>(value);
		break;
	case Type::eWrapperType_string:
		*static_cast<std::string*>(variable.ptr) = std::get<std::string>(value);
		break;
	case Type::eWrapperType_ZobVector3:
	{
		const auto& source = std::get<VectorValue>(value);
		auto* target = static_cast<ZobVector3*>(variable.ptr);
		target->x = source.x;
		target->y = source.y;
		target->z = source.z;
		target->w = source.w;
		break;
	}
	case Type::eWrapperType_zobColor:
	{
		const auto& color = std::get<ColorValue>(value);
		static_cast<ZobColor*>(variable.ptr)->Set(color.a, color.r, color.g, color.b);
		break;
	}
	case Type::eWrapperType_zobEntity:
	{
		const zobId id = std::get<ReferenceValue>(value).id;
		auto* entity = id ? ZobEntity::GetEntity<ZobEntity>(id) : nullptr;
		if ((id && !entity) || !variable.setEntity || !variable.setEntity(variable.ptr, entity))
			return false;
		break;
	}
	default:
		return false;
	}
	if (variable.callback)
		variable.callback(variable.id);
	return true;
}

void EditorHistory::Record(const Property& before)
{
	const auto after = ReadProperty(before);
	if (!after)
	{
		DirectZob::LogWarning("Cannot record edit for %s; history cleared", before.name.c_str());
		Clear();
		return;
	}
	if (before.value == *after)
		return;
	Append(Entry{before, *after, 0, std::nullopt});
}

void EditorHistory::RecordCreation(zobId id)
{
	auto* object = ZobEntity::GetEntity<ZobObject>(id);
	auto* parent = object ? object->GetParent() : nullptr;
	if (!object || ZobEntity::GetType(id) != ZobEntity::type_scene ||
		ZobEntity::GetSubType(id) != ZobEntity::subtype_zobOject ||
		object->IsMarkedForDeletion() || !parent || parent->IsEditorObject() ||
		parent->IsMarkedForDeletion() || object->GetName() == "root" ||
		!object->GetComponents()->empty() || !object->GetChildren()->empty() ||
		!HasStandardObjectVariables(object->GetVariablesExposer()))
	{
		DirectZob::LogWarning("Cannot record object creation; history cleared");
		Clear();
		return;
	}
	auto children = SceneChildren(parent);
	if (children.empty() || children.back() != id)
	{
		DirectZob::LogWarning("Cannot record object creation with unexpected child order; history cleared");
		Clear();
		return;
	}
	auto beforeChildren = children;
	beforeChildren.pop_back();
	auto* physics = object->GetPhysicComponentNoConst();
	auto* body = physics->GetRigidBody();
	const auto transform = ReadTransform(object);
	if (!IsFiniteTransform(transform) || !std::isfinite(*physics->GetMassAddress()) ||
		!std::isfinite(body->getMass()) || body->getMass() <= 0 ||
		*physics->GetBodyTypeAddress() != ZobPhysicComponent::eRigidBody_static ||
		body->getType() != reactphysics3d::BodyType::STATIC)
	{
		DirectZob::LogWarning("Cannot record object creation with non-static or invalid physics; history cleared");
		Clear();
		return;
	}
	Creation creation{id, ParentId(parent), object->GetName(), transform, false, object->IsVisible(),
		static_cast<int>(*physics->GetBodyTypeAddress()), *physics->GetActiveAddress(),
		*physics->GetMassAddress(), body->getMass(), body->isActive(), static_cast<int>(body->getType()),
		object->GetVariablesExposer()->GetWrappedVariables()->size(),
		std::move(beforeChildren), std::move(children)};
	Property property{Property::Owner::Entity, id, 0, ZobVariablesExposer::eWrapperType_unset,
		"object creation", 0};
	Append(Entry{std::move(property), 0, 0, std::move(creation)});
}

bool EditorHistory::DeleteSimpleObject(zobId id)
{
	auto* object = ZobEntity::GetEntity<ZobObject>(id);
	auto* parent = object ? object->GetParent() : nullptr;
	if (!object || ZobEntity::GetType(id) != ZobEntity::type_scene ||
		ZobEntity::GetSubType(id) != ZobEntity::subtype_zobOject ||
		!parent || parent->IsEditorObject() || parent->IsMarkedForDeletion() ||
		HasMarkedObjects() || object->GetName() == "root" ||
		!object->GetChildren()->empty() || !object->GetComponents()->empty() ||
		!HasStandardObjectVariables(object->GetVariablesExposer()) || HasExternalReferences(object))
	{
		DirectZob::LogWarning("Object deletion is not supported by undo; history will be cleared");
		return false;
	}
	const auto transform = ReadTransform(object);
	auto* physics = object->GetPhysicComponentNoConst();
	auto* body = physics->GetRigidBody();
	if (!IsFiniteTransform(transform) || !std::isfinite(*physics->GetMassAddress()) ||
		!std::isfinite(body->getMass()) || body->getMass() <= 0 ||
		*physics->GetBodyTypeAddress() != ZobPhysicComponent::eRigidBody_static ||
		body->getType() != reactphysics3d::BodyType::STATIC)
	{
		DirectZob::LogWarning("Object deletion with non-static or invalid physics is not supported by undo");
		return false;
	}
	auto allChildren = *parent->GetChildren();
	auto child = std::find(allChildren.begin(), allChildren.end(), object);
	if (child == allChildren.end() || std::count(allChildren.begin(), allChildren.end(), object) != 1)
	{
		DirectZob::LogWarning("Cannot record deletion with an inconsistent hierarchy");
		return false;
	}
	auto presentChildren = SceneChildren(parent);
	auto uniqueChildren = presentChildren;
	std::sort(uniqueChildren.begin(), uniqueChildren.end());
	if (std::adjacent_find(uniqueChildren.begin(), uniqueChildren.end()) != uniqueChildren.end())
	{
		DirectZob::LogWarning("Cannot record deletion with duplicate children");
		return false;
	}
	std::swap(*child, allChildren.back());
	allChildren.pop_back();
	std::vector<zobId> absentChildren;
	for (auto* remaining : allChildren)
	{
		if (!remaining->IsEditorObject())
			absentChildren.push_back(remaining->GetIdValue());
	}
	Creation deletion{id, ParentId(parent), object->GetName(), transform, true, object->IsVisible(),
		static_cast<int>(*physics->GetBodyTypeAddress()), *physics->GetActiveAddress(),
		*physics->GetMassAddress(), body->getMass(), body->isActive(), static_cast<int>(body->getType()),
		object->GetVariablesExposer()->GetWrappedVariables()->size(),
		std::move(absentChildren), std::move(presentChildren)};
	Property property{Property::Owner::Entity, id, 0, ZobVariablesExposer::eWrapperType_unset,
		"object deletion", 0};
	RemoveRecordedObject(id);
	Append(Entry{std::move(property), 0, 0, std::move(deletion)});
	return true;
}

void EditorHistory::Append(Entry entry)
{
	while (m_entries.size() > m_position)
	{
		m_bytes -= m_entries.back().bytes;
		m_entries.pop_back();
	}
	while (!m_entries.empty() && m_entries.size() >= MaxActions)
	{
		m_bytes -= m_entries.front().bytes;
		m_entries.erase(m_entries.begin());
		--m_position;
	}
	m_entries.push_back(std::move(entry));
	auto& stored = m_entries.back();
	stored.bytes = stored.before.name.capacity() + 1 + ValueBytes(stored.before.value) + ValueBytes(stored.after);
	if (stored.creation)
		stored.bytes += stored.creation->name.capacity() + 1 +
			(stored.creation->beforeChildren.capacity() + stored.creation->afterChildren.capacity()) * sizeof(zobId);
	m_bytes += stored.bytes;
	++m_position;
	const size_t fixedBytes = sizeof(EditorHistory) + m_entries.capacity() * sizeof(Entry);
	while (m_entries.size() > 1 && (fixedBytes > MaxBytes || m_bytes > MaxBytes - fixedBytes))
	{
		m_bytes -= m_entries.front().bytes;
		m_entries.erase(m_entries.begin());
		--m_position;
	}
	if (fixedBytes > MaxBytes || m_bytes > MaxBytes - fixedBytes)
	{
		DirectZob::LogWarning("Edit exceeds history memory limit; history cleared");
		Clear();
	}
}

bool EditorHistory::Apply(const Entry& entry, bool undo)
{
	if (entry.creation)
		return ApplyCreation(*entry.creation, undo);
	const auto current = ReadProperty(entry.before);
	const Value& expected = undo ? entry.after : entry.before.value;
	if (!current || !(*current == expected) || !WriteProperty(entry.before, undo ? entry.before.value : entry.after))
	{
		DirectZob::LogError("Cannot %s edit for %s: the target or its value changed",
			undo ? "undo" : "redo", entry.before.name.c_str());
		return false;
	}
	return true;
}

bool EditorHistory::ApplyCreation(const Creation& creation, bool undo)
{
	auto* parent = FindParent(creation.parent);
	auto* object = ZobEntity::GetEntity<ZobObject>(creation.id);
	const bool remove = undo != creation.deletion;
	const auto fail = [undo, &creation]()
	{
		DirectZob::LogError("Cannot %s object %s: the object, parent, references or child order changed",
			undo ? "undo" : "redo", creation.deletion ? "deletion" : "creation");
		return false;
	};
	if (!parent || parent->IsEditorObject() || parent->IsMarkedForDeletion() || HasMarkedObjects() ||
		SceneChildren(parent) != (remove ? creation.afterChildren : creation.beforeChildren))
		return fail();
	if (remove)
	{
		if (!object || object->GetParent() != parent || object->IsMarkedForDeletion() ||
			object->GetName() != creation.name || object->IsVisible() != creation.visible ||
			!object->GetChildren()->empty() || !object->GetComponents()->empty() ||
			object->GetVariablesExposer()->GetWrappedVariables()->size() != creation.variableCount ||
			!HasStandardObjectVariables(object->GetVariablesExposer()) ||
			!(ReadTransform(object) == creation.transform) || HasExternalReferences(object))
			return fail();
		auto* physics = object->GetPhysicComponentNoConst();
		auto* body = physics->GetRigidBody();
		if (static_cast<int>(*physics->GetBodyTypeAddress()) != creation.bodyType ||
			*physics->GetActiveAddress() != creation.active || *physics->GetMassAddress() != creation.mass ||
			body->getMass() != creation.rigidMass || body->isActive() != creation.rigidActive ||
			static_cast<int>(body->getType()) != creation.rigidType)
			return fail();
		RemoveRecordedObject(creation.id);
		SetSceneChildOrder(parent, creation.beforeChildren);
		return true;
	}
	if (ZobEntity::GetEntity<ZobEntity>(creation.id))
		return fail();
	auto expectedChildren = creation.afterChildren;
	auto absentChildren = creation.beforeChildren;
	expectedChildren.erase(std::remove(expectedChildren.begin(), expectedChildren.end(), creation.id), expectedChildren.end());
	std::sort(expectedChildren.begin(), expectedChildren.end());
	std::sort(absentChildren.begin(), absentChildren.end());
	if (expectedChildren != absentChildren ||
		std::count(creation.afterChildren.begin(), creation.afterChildren.end(), creation.id) != 1 ||
		std::adjacent_find(expectedChildren.begin(), expectedChildren.end()) != expectedChildren.end())
		return fail();
	for (zobId id : creation.afterChildren)
	{
		if (id == creation.id)
			continue;
		auto* child = ZobEntity::GetEntity<ZobObject>(id);
		if (!child || child->GetParent() != parent)
			return fail();
	}
	object = DirectZob::GetInstance()->GetZobObjectManager()->CreateZobObjectWithId(
		parent, creation.name, creation.id);
	if (!object)
		return fail();
	auto* physics = object->GetPhysicComponentNoConst();
	if (object->GetVariablesExposer()->GetWrappedVariables()->size() != creation.variableCount ||
		!HasStandardObjectVariables(object->GetVariablesExposer()))
	{
		RemoveRecordedObject(creation.id);
		return fail();
	}
	object->SetName(creation.name);
	WriteTransform(object, creation.transform);
	*physics->GetBodyTypeAddress() = static_cast<ZobPhysicComponent::eRigidBodyType>(creation.bodyType);
	*physics->GetActiveAddress() = creation.active;
	*physics->GetMassAddress() = creation.mass;
	auto* body = physics->GetRigidBody();
	body->setType(static_cast<reactphysics3d::BodyType>(creation.rigidType));
	body->setMass(creation.rigidMass);
	body->setIsActive(creation.rigidActive);
	object->SetVisible(creation.visible, false);
	SetSceneChildOrder(parent, creation.afterChildren);
	return true;
}

void EditorHistory::RemoveRecordedObject(zobId id)
{
	m_removingId = id;
	auto* objects = DirectZob::GetInstance()->GetZobObjectManager();
	objects->RemoveZobObject(ZobEntity::GetEntity<ZobObject>(id));
	objects->DeleteMarkedObjects();
	m_removingId = 0;
}

zobId EditorHistory::UndoRemovalTarget() const
{
	return CanUndo() && m_entries[m_position - 1].creation && !m_entries[m_position - 1].creation->deletion
		? m_entries[m_position - 1].creation->id : 0;
}

zobId EditorHistory::UndoRestorationTarget() const
{
	return CanUndo() && m_entries[m_position - 1].creation && m_entries[m_position - 1].creation->deletion
		? m_entries[m_position - 1].creation->id : 0;
}

zobId EditorHistory::RedoRemovalTarget() const
{
	return CanRedo() && m_entries[m_position].creation && m_entries[m_position].creation->deletion
		? m_entries[m_position].creation->id : 0;
}

zobId EditorHistory::RedoRestorationTarget() const
{
	return CanRedo() && m_entries[m_position].creation && !m_entries[m_position].creation->deletion
		? m_entries[m_position].creation->id : 0;
}

bool EditorHistory::Undo()
{
	if (!CanUndo() || !Apply(m_entries[m_position - 1], true))
		return false;
	--m_position;
	return true;
}

bool EditorHistory::Redo()
{
	if (!CanRedo() || !Apply(m_entries[m_position], false))
		return false;
	++m_position;
	return true;
}

void EditorHistory::Clear()
{
	m_entries.clear();
	m_position = 0;
	m_bytes = 0;
}
