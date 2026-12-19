#pragma once

#include "../DirectZobEngine/Misc/ZobVariablesExposer.h"
#include <optional>
#include <string>
#include <variant>
#include <vector>

class EditorHistory
{
public:
	struct VectorValue
	{
		float x, y, z, w;
		bool operator==(const VectorValue& other) const
		{
			return x == other.x && y == other.y && z == other.z && w == other.w;
		}
	};
	struct ColorValue
	{
		uint a, r, g, b;
		bool operator==(const ColorValue& other) const
		{
			return a == other.a && r == other.r && g == other.g && b == other.b;
		}
	};
	struct ReferenceValue
	{
		zobId id;
		bool operator==(const ReferenceValue& other) const { return id == other.id; }
	};
	struct TransformValue
	{
		float x, y, z, qx, qy, qz, qw, sx, sy, sz;
		bool operator==(const TransformValue& other) const
		{
			return x == other.x && y == other.y && z == other.z && qx == other.qx &&
				qy == other.qy && qz == other.qz && qw == other.qw &&
				sx == other.sx && sy == other.sy && sz == other.sz;
		}
	};
	struct MeshVisibility
	{
		zobId id;
		bool visible;
		bool operator==(const MeshVisibility& other) const { return id == other.id && visible == other.visible; }
	};
	struct VisibilityValue
	{
		bool visible;
		std::vector<MeshVisibility> meshes;
		bool operator==(const VisibilityValue& other) const { return visible == other.visible && meshes == other.meshes; }
	};
	struct ParentValue
	{
		zobId id;
		TransformValue transform;
		std::vector<zobId> children;
		zobId otherId;
		std::vector<zobId> otherChildren;
		bool operator==(const ParentValue& other) const
		{
			return id == other.id && transform == other.transform && children == other.children &&
				otherId == other.otherId && otherChildren == other.otherChildren;
		}
	};
	using Value = std::variant<int, uint, float, bool, std::string, VectorValue, ColorValue, ReferenceValue,
		TransformValue, VisibilityValue, ParentValue>;

	struct Property
	{
		enum class Owner { Entity, Engine, Scene, Transform, Visibility, Parent };
		Owner owner;
		zobId id;
		size_t index;
		ZobVariablesExposer::eWrapperType type;
		std::string name;
		Value value;
	};

	std::optional<Property> Capture(const ZobVariablesExposer::wrapperData& variable) const;
	std::optional<Property> CaptureTransform(zobId id) const;
	std::optional<Property> CaptureVisibility(zobId id) const;
	std::optional<Property> CaptureParent(zobId id, zobId otherParentId) const;
	void Record(const Property& before);
	void RecordCreation(zobId id);
	bool DeleteSimpleObject(zobId id);
	bool Undo();
	bool Redo();
	zobId UndoRemovalTarget() const;
	zobId UndoRestorationTarget() const;
	zobId RedoRemovalTarget() const;
	zobId RedoRestorationTarget() const;
	bool IsRemovingRecordedObject(zobId id) const { return id && m_removingId == id; }
	bool CanUndo() const { return m_position > 0; }
	bool CanRedo() const { return m_position < m_entries.size(); }
	void Clear();

private:
	struct Creation
	{
		zobId id;
		zobId parent;
		std::string name;
		TransformValue transform;
		bool deletion;
		bool visible;
		int bodyType;
		bool active;
		float mass;
		float rigidMass;
		bool rigidActive;
		int rigidType;
		size_t variableCount;
		std::vector<zobId> beforeChildren;
		std::vector<zobId> afterChildren;
	};
	struct Entry
	{
		Property before;
		Value after;
		size_t bytes;
		std::optional<Creation> creation;
	};
	const ZobVariablesExposer::wrapperData* Resolve(const Property& property) const;
	static std::optional<Value> Read(const ZobVariablesExposer::wrapperData& variable);
	static bool Write(const ZobVariablesExposer::wrapperData& variable, const Value& value);
	std::optional<Value> ReadProperty(const Property& property) const;
	bool WriteProperty(const Property& property, const Value& value) const;
	void Append(Entry entry);
	bool Apply(const Entry& entry, bool undo);
	bool ApplyCreation(const Creation& creation, bool undo);
	void RemoveRecordedObject(zobId id);
	std::vector<Entry> m_entries;
	size_t m_position = 0;
	size_t m_bytes = 0;
	zobId m_removingId = 0;
};
