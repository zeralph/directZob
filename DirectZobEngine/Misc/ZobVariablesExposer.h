#pragma once
#include <assert.h>
#include <vector>
#include <string>
#include "../Types.h"
#include "../Rendering/Color.h"
#include "ZobFilePath.h"
#include "../ZobObjects/ZobEntity.h"
#include <type_traits>

class ZobEntity;
class ZobVector2;
class ZobVector3;
class ZobObject;
class TiXmlNode;
class TiXmlElement;
class ZobVariablesExposer
{
public:

	typedef void (*wrapperCallback)(zobId id);
	enum eWrapperType
	{
		eWrapperType_unset = 0,
		eWrapperType_int,
		eWrapperType_float,
		eWrapperType_string,
		eWrapperType_ZobVector2,
		eWrapperType_ZobVector3,
		eWrapperType_enum,
		eWrapperType_bool,
		eWrapperType_zobId,
		eWrapperType_path,
		eWrapperType_zobEntity,
		eWrapperType_zobColor,
		eWrapperType_uint,
		eWrapperType_action,
		eWrapperType_startGroup,
		eWrapperType_endGroup,
		eWrapperType_enumCombo,
		__eWrapperType_MAX__
	};

	class wrapperData
	{
	public:
		wrapperData(zobId id) { id = id; ptr = NULL; }
		~wrapperData()
		{
			ptr = NULL;
			enumValues.clear();
			enumNames.clear();
		}
		zobId id;
		eWrapperType type;
		bool bReadOnly;
		bool bSave;
		bool bVisible;
		void* ptr;
		wrapperCallback callback;
		std::string name;
		std::string internalName;
		std::string strValue;
		//for enums
		std::vector<int> enumValues;
		std::vector<std::string> enumNames;
		void Load(bool callCb);
		void Init();
		//for ZobEntities
		ZobEntity::ZobSubType zobSubType;
		std::string strType;
		ZobEntity* (*getEntity)(void*);
		bool (*setEntity)(void*, ZobEntity*);
		bool (*acceptsEntity)(ZobEntity*);
	};

	ZobVariablesExposer(zobId id);
	~ZobVariablesExposer();

	const std::vector<wrapperData>* GetWrappedVariables() const { return &m_wrappedVariables; }
	TiXmlNode* SaveUnderNode(TiXmlNode* node);
	void Load(bool callCb);
	void ReadNode(TiXmlNode* node);
	void ClearEntityReferences(const ZobEntity* entity);

	void ChangeId(zobId zid);

	void StartGroup(const char* name)
	{
		wrapperData w = wrapperData(m_zobId);
		w.Init();
		w.type = eWrapperType_startGroup;
		w.name = std::string(name);
		w.bReadOnly = true;
		w.bSave = false;
		w.bVisible = true;
		m_wrappedVariables.push_back(w);
	}

	void EndGroup()
	{
		wrapperData w = wrapperData(m_zobId);
		w.Init();
		w.type = eWrapperType_endGroup;
		w.name = std::string("end");
		w.bReadOnly = true;
		w.bSave = false;
		w.bVisible = true;
		m_wrappedVariables.push_back(w);
	}

	void WrapAction(const char* name, wrapperCallback cb)
	{
		wrapperData w = wrapperData(m_zobId);
		w.Init();
		std::string s;
		w.name = std::string(name);
		s = "";
		s = s.append("_").append(w.name);
		w.id = m_zobId;
		w.internalName = s;
		w.type = eWrapperType::eWrapperType_action;
		w.ptr = (void*)NULL;
		w.callback = cb;
		w.bReadOnly = true;
		w.bSave = false;
		m_wrappedVariables.push_back(w);
	}

	template<typename T>
	void WrapEntity(const char* name, T* ptr, wrapperCallback cb, bool bReadOnly, bool bSave)
	{
		wrapperData w = wrapperData(m_zobId);
		w.Init();
		std::string s;
		w.name = std::string(name);
		s = "";
		s = s.append("_").append(w.name);
		w.id = m_zobId;
		w.internalName = s;
		w.type = eWrapperType_zobEntity;
		w.ptr = (void*)ptr;
		static_assert(std::is_pointer<T>::value, "Wrapped entity must be a pointer");
		w.getEntity = [](void* value) -> ZobEntity*
		{
			return *static_cast<T*>(value);
		};
		w.acceptsEntity = [](ZobEntity* entity) -> bool
		{
			return !entity || dynamic_cast<typename std::remove_pointer<T>::type*>(entity) != nullptr;
		};
		w.setEntity = [](void* value, ZobEntity* entity) -> bool
		{
			if (!entity)
			{
				*static_cast<T*>(value) = nullptr;
				return true;
			}
			auto* typed = dynamic_cast<typename std::remove_pointer<T>::type*>(entity);
			if (!typed)
				return false;
			*static_cast<T*>(value) = typed;
			return true;
		};
		w.zobSubType = ZobEntity::GetSubType(m_zobId);
		w.callback = cb;
		w.bReadOnly = bReadOnly;
		w.bSave = bSave;
		w.strType = typeid(T).name();
		size_t f = w.strType.find('*');
		if (f > 0)
		{
			w.strType = w.strType.substr(0, f - 1);
		}
		m_wrappedVariables.push_back(w);
	}

	template<typename T>
	void WrapVariable(const char* name, T* ptr, wrapperCallback cb, bool bReadOnly, bool bSave, bool bVisible = true)
	{
		eWrapperType type = eWrapperType::__eWrapperType_MAX__;
		if (std::is_same<T, int>::value)
		{
			type = eWrapperType_int;
		}
		else if (std::is_same<T, float>::value)
		{
			type = eWrapperType_float;
		}
		else if (std::is_same<T, std::string>::value)
		{
			type = eWrapperType_string;
		}
		else if (std::is_same<T, ZobVector2>::value)
		{
			type = eWrapperType_ZobVector2;
		}
		else if (std::is_same<T, ZobVector3>::value)
		{
			type = eWrapperType_ZobVector3;
		}
		else if (std::is_same<T, bool>::value)
		{
			type = eWrapperType_bool;
		}
		else if (std::is_same<T, DirectZobType::zobId>::value)
		{
			type = eWrapperType_zobId;
		}
		//else if (std::is_same<T, ZobObject*>::value)
		//{
		//	type = eWrapperType_zobEntity;
		//}
		else if (std::is_same<T, ZobFilePath>::value)
		{
			type = eWrapperType_path;
		}
		else if (std::is_same<T, ZobColor>::value)
		{
			type = eWrapperType_zobColor;
		}
		else if (std::is_same<T, uint>::value)
		{
			type = eWrapperType_uint;
		}
		else
		{
			assert(false);
		}

		assert(type != eWrapperType::__eWrapperType_MAX__);
		wrapperData w = wrapperData(m_zobId);
		w.Init();
		std::string s;
		w.name = std::string(name);
		s = "";
		s = s.append("_").append(w.name);
		w.id = m_zobId;
		w.internalName = s;
		w.type = type;
		w.ptr = (void*)ptr;
		w.callback = cb;
		w.bReadOnly = bReadOnly;
		w.bSave = bSave;
		w.bVisible = bVisible;
		m_wrappedVariables.push_back(w);
	}

	template<typename E>
	void WrapEnum(const char* name, E* ptr, int nbParams, E* enumValues, const char** enumNames, wrapperCallback cb, bool bMultipleSelection, bool bReadOnly, bool bSave, bool bVisible = true)
	{
		wrapperData w = wrapperData(m_zobId);
		w.Init();
		std::string s;
		w.name = std::string(name);
		s = "";
		s = s.append("_").append(w.name);
		w.internalName = s;
		w.id = m_zobId;
		w.bVisible = bVisible;
		if (bMultipleSelection)
		{
			w.type = eWrapperType_enumCombo;
		}
		else
		{
			w.type = eWrapperType_enum;
		}
		w.ptr = ptr;
		w.callback = cb;
		w.bReadOnly = bReadOnly;
		w.bSave = bSave;
		w.enumValues.reserve(nbParams);
		w.enumNames.reserve(nbParams);
		for (int i = 0; i < nbParams; i++)
		{
			int v = (int)enumValues[i];
			w.enumValues.push_back(v);
			w.enumNames.push_back(enumNames[i]);
		}
		m_wrappedVariables.push_back(w);
	}

private:
	zobId m_zobId;
	std::vector<wrapperData> m_wrappedVariables;
};