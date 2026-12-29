#include "DaydreamPCH.h"
#include "Commands.h"

#include "SceneEdit.h"

namespace Daydream
{
	namespace
	{
		bool Fail(String& _outError, StringView _message)
		{
			_outError = _message;
			return false;
		}

		// 없으면 null을 돌려주고 이유를 쓴다
		Entity Find(const Workspace& _workspace, EntityId _id, String& _outError)
		{
			const Entity entity = FindEntity(_workspace.GetScene(), _id);
			if (entity.IsNull()) Fail(_outError, "there is no entity " + _id.ToString());
			return entity;
		}

		const ComponentType* FindType(const Workspace& _workspace, StringView _name, String& _outError)
		{
			const ComponentType* type = _workspace.GetComponents().Find(_name);
			if (type == nullptr) Fail(_outError, "there is no component " + String(_name));
			return type;
		}

		// 이 엔티티가 가진 컴포넌트만 찾는다
		const ComponentType* FindOwnType(const Workspace& _workspace, Entity _entity, StringView _name, String& _outError)
		{
			const ComponentType* type = FindType(_workspace, _name, _outError);
			if (type == nullptr || type->has(_workspace.GetScene().store, _entity)) return type;

			Fail(_outError, "the entity has no " + type->name);
			return nullptr;
		}
	}

	EntityId CreateEntity(Workspace& _workspace, const String& _name, EntityId _parent, String& _outError)
	{
		const Entity parent = _parent.IsNull() ? Entity{} : Find(_workspace, _parent, _outError);
		if (parent.IsNull() && !_parent.IsNull()) return {};

		SceneEdit edit(_workspace, "Create Entity");
		const Entity entity = edit.Create(_name);
		SetParent(edit.Change(entity), entity, parent);
		const EntityId id = GetId(_workspace.GetScene(), entity);
		_workspace.Select(id);
		edit.Finish();
		return id;
	}

	EntityId CreateCamera(Workspace& _workspace, String& _outError)
	{
		SceneEdit edit(_workspace, "Create Camera");
		const EntityId camera = CreateEntity(_workspace, "Camera", {}, _outError);
		if (camera.IsNull() || !AddComponent(_workspace, camera, "Camera", _outError)) return {};

		edit.Finish();
		return camera;
	}

	bool DeleteEntity(Workspace& _workspace, EntityId _entity, String& _outError)
	{
		const Entity entity = Find(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;

		SceneEdit edit(_workspace, "Delete Entity");
		edit.Destroy(entity);
		edit.Finish();
		return true;
	}

	bool SetParent(Workspace& _workspace, EntityId _entity, EntityId _parent, String& _outError)
	{
		const Entity entity = Find(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;
		const Entity parent = _parent.IsNull() ? Entity{} : Find(_workspace, _parent, _outError);
		if (parent.IsNull() && !_parent.IsNull()) return false;
		if (IsInside(_workspace.GetScene(), parent, entity)) return Fail(_outError, "an entity cannot be moved into itself or its children");

		SceneEdit edit(_workspace, "Change Parent");
		SetParent(edit.Change(entity), entity, parent);
		edit.Finish();
		return true;
	}

	bool RenameEntity(Workspace& _workspace, EntityId _entity, const String& _name, String& _outError)
	{
		const Entity entity = Find(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;

		SceneEdit edit(_workspace, "Rename Entity", "name");
		DreamECS::EntityStore& store = edit.Change(entity).store;
		if (_name.IsEmpty()) store.Remove<NameComponent>(entity);
		else store.Set(entity, NameComponent{ _name });
		edit.Finish();
		return true;
	}

	bool SetField(Workspace& _workspace, EntityId _entity, StringView _component, StringView _field, const DataValue& _value, String& _outError)
	{
		const Entity entity = Find(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;
		const ComponentType* type = FindOwnType(_workspace, entity, _component, _outError);
		if (type == nullptr) return false;

		const String path = type->name + "." + String(_field);
		SceneEdit edit(_workspace, "Change " + type->name, path);
		for (const Field& field : type->getFields(edit.Change(entity).store, entity))
		{
			if (field.name != _field) continue;

			DataValue value = _value;
			if (field.type == FieldType::Transform && _value.GetType() == DataValue::Type::Object)
			{
				value = WriteField(field);
				for (UInt32 i = 0; i < _value.GetSize(); i++) value.Set(_value.GetKey(i), _value.At(i));
			}
			if (!ReadField(value, field, _outError))
			{
				_outError = path + _outError;
				return false;
			}
			if (field.type == FieldType::Float)
			{
				const Float32 number = *static_cast<const Float32*>(field.data);
				if (number < field.min) return Fail(_outError, path + " must be at least " + ToString(field.min));
				if (number > field.max) return Fail(_outError, path + " must be at most " + ToString(field.max));
			}
			edit.Finish();
			return true;
		}
		return Fail(_outError, type->name + " has no field " + String(_field));
	}

	bool CanAddComponent(const Workspace& _workspace, EntityId _entity, StringView _component, String& _outError)
	{
		const Entity entity = Find(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;
		const ComponentType* type = FindType(_workspace, _component, _outError);
		if (type == nullptr) return false;

		for (const ComponentType& other : _workspace.GetComponents().GetTypes())
		{
			const bool isInTheWay = &other == type || (!type->group.IsEmpty() && other.group == type->group);
			if (isInTheWay && other.has(_workspace.GetScene().store, entity)) return Fail(_outError, "the entity has a " + other.name + " already");
		}
		return true;
	}

	bool AddComponent(Workspace& _workspace, EntityId _entity, StringView _component, String& _outError)
	{
		if (!CanAddComponent(_workspace, _entity, _component, _outError)) return false;

		const Entity entity = FindEntity(_workspace.GetScene(), _entity);
		const ComponentType* type = _workspace.GetComponents().Find(_component);
		SceneEdit edit(_workspace, "Add " + type->name);
		type->add(edit.Change(entity).store, entity);
		edit.Finish();
		return true;
	}

	bool ReplaceComponent(Workspace& _workspace, EntityId _entity, StringView _from, StringView _to, String& _outError)
	{
		const Entity entity = Find(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;
		const ComponentType* from = FindOwnType(_workspace, entity, _from, _outError);
		if (from == nullptr) return false;
		const ComponentType* to = FindType(_workspace, _to, _outError);
		if (to == nullptr) return false;
		if (from == to) return true;
		if (from->group.IsEmpty() || from->group != to->group) return Fail(_outError, from->name + " cannot become a " + to->name);
		if (to->has(_workspace.GetScene().store, entity)) return Fail(_outError, "the entity has a " + to->name + " already");

		SceneEdit edit(_workspace, "Change " + from->name + " to " + to->name);
		ReplaceComponent(edit.Change(entity).store, entity, *from, *to);
		edit.Finish();
		return true;
	}
}
