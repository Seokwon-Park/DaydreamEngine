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

		// 고칠 엔티티를 찾는다. 없거나 지금 고칠 수 없으면 null을 돌려주고 이유를 쓴다
		Entity FindToEdit(const Workspace& _workspace, EntityId _id, String& _outError)
		{
			if (!_workspace.CanEdit(_outError)) return {};
			const Entity entity = FindEntity(_workspace.GetScene(), _id);
			if (entity.IsNull()) Fail(_outError, "there is no entity " + _id.ToString());
			return entity;
		}

		void AddTopmost(const Scene& _scene, const Array<Entity>& _siblings, const HashSet<EntityId>& _ids, Array<Entity>& _result)
		{
			for (Entity entity : _siblings)
			{
				if (_ids.Contains(GetId(_scene, entity))) _result.Add(entity);
				else AddTopmost(_scene, _scene.store.Find<HierarchyComponent>(entity)->children, _ids, _result);
			}
		}

		// 고칠 엔티티들을 목록에 보이는 순서로 찾는다. 부모도 들어 있는 것은 뺀다.
		// 하나라도 없거나 지금 고칠 수 없으면 비어 있는 것을 돌려주고 이유를 쓴다
		Array<Entity> FindTopmostToEdit(const Workspace& _workspace, const Array<EntityId>& _entities, String& _outError)
		{
			if (_entities.IsEmpty()) Fail(_outError, "there are no entities to change");
			HashSet<EntityId> ids;
			for (EntityId id : _entities)
			{
				if (FindToEdit(_workspace, id, _outError).IsNull()) return {};
				ids.Add(id);
			}
			Array<Entity> result;
			AddTopmost(_workspace.GetScene(), _workspace.GetScene().rootEntities, ids, result);
			return result;
		}

		// 실행 취소에 보이는 이름. "Delete Entity", "Delete 3 Entities"
		String MakeEditName(StringView _verb, const Array<Entity>& _entities)
		{
			return String(_verb) + (_entities.Size() == 1 ? String(" Entity") : " " + ToString(_entities.Size()) + " Entities");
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

		// "Box 12"를 "Box"와 12로 나눈다. 번호가 없으면 1
		StringView SplitNumber(StringView _name, UInt32& _outNumber)
		{
			UInt32 begin = _name.Size();
			while (begin > 0 && _name[begin - 1] >= '0' && _name[begin - 1] <= '9') begin--;

			_outNumber = 1;
			const UInt32 count = _name.Size() - begin;
			if (count == 0 || count > 9 || begin < 2 || _name[begin - 1] != ' ' || _name[begin] == '0') return _name;

			_outNumber = 0;
			for (UInt32 i = begin; i < _name.Size(); i++) _outNumber = _outNumber * 10 + (_name[i] - '0');
			return _name.Left(begin - 1);
		}

		// 형제 중에 "Box"와 "Box 4"가 있으면 "Box 5"
		String MakeCopyName(const Scene& _scene, Entity _entity)
		{
			const NameComponent* name = _scene.store.Find<NameComponent>(_entity);
			if (name == nullptr || name->name.IsEmpty()) return "";

			UInt32 number = 1;
			const StringView base = SplitNumber(name->name, number);
			const HierarchyComponent* parent = _scene.store.Find<HierarchyComponent>(GetParent(_scene, _entity));
			for (Entity sibling : parent != nullptr ? parent->children : _scene.rootEntities)
			{
				const NameComponent* other = _scene.store.Find<NameComponent>(sibling);
				UInt32 otherNumber = 1;
				if (other != nullptr && SplitNumber(other->name, otherNumber) == base && otherNumber > number) number = otherNumber;
			}
			return String(base) + " " + ToString(number + 1);
		}

		// 자식까지 복사해서 _parent의 마지막 자식으로 둔다. 실행 취소처럼 씬 파일에 저장되는 것만 복사한다. 실패하면 null
		Entity CopyEntity(SceneEdit& _edit, const Workspace& _workspace, Entity _entity, Entity _parent, String& _outError)
		{
			const Scene& scene = _workspace.GetScene();
			const Entity copy = _edit.Create();
			Scene& changedScene = _edit.Change(copy);
			SetParent(changedScene, copy, _parent);

			DataValue data = WriteEntity(scene, _entity, _workspace.GetComponents());
			data.Set("id", GetId(scene, copy).ToString());
			if (!ReadEntity(data, _workspace.GetComponents(), changedScene, _outError))
			{
				_outError = "cannot copy " + GetDisplayName(scene, _entity) + ": " + _outError;
				return {};
			}

			const Array<Entity> children = scene.store.Find<HierarchyComponent>(_entity)->children;   // 엔티티를 만들면 주소가 바뀔 수 있다
			for (Entity child : children)
			{
				if (CopyEntity(_edit, _workspace, child, copy, _outError).IsNull()) return {};
			}
			return copy;
		}
	}

	EntityId CreateEntity(Workspace& _workspace, const String& _name, EntityId _parent, String& _outError)
	{
		if (!_workspace.CanEdit(_outError)) return {};
		const Entity parent = _parent.IsNull() ? Entity{} : FindToEdit(_workspace, _parent, _outError);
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
		if (!_workspace.CanEdit(_outError)) return {};

		SceneEdit edit(_workspace, "Create Camera");
		const EntityId camera = CreateEntity(_workspace, "Camera", {}, _outError);
		if (camera.IsNull() || !AddComponent(_workspace, camera, "Camera", _outError)) return {};

		edit.Finish();
		return camera;
	}

	bool DeleteEntity(Workspace& _workspace, EntityId _entity, String& _outError)
	{
		return DeleteEntities(_workspace, { _entity }, _outError);
	}

	bool DeleteEntities(Workspace& _workspace, const Array<EntityId>& _entities, String& _outError)
	{
		const Array<Entity> entities = FindTopmostToEdit(_workspace, _entities, _outError);
		if (entities.IsEmpty()) return false;

		SceneEdit edit(_workspace, MakeEditName("Delete", entities));
		for (Entity entity : entities) edit.Destroy(entity);
		edit.Finish();
		return true;
	}

	EntityId DuplicateEntity(Workspace& _workspace, EntityId _entity, String& _outError)
	{
		const Array<EntityId> copies = DuplicateEntities(_workspace, { _entity }, _outError);
		return copies.IsEmpty() ? EntityId{} : copies[0];
	}

	Array<EntityId> DuplicateEntities(Workspace& _workspace, const Array<EntityId>& _entities, String& _outError)
	{
		const Array<Entity> entities = FindTopmostToEdit(_workspace, _entities, _outError);
		if (entities.IsEmpty()) return {};

		const Scene& scene = _workspace.GetScene();
		Array<EntityId> copies;
		SceneEdit edit(_workspace, MakeEditName("Duplicate", entities));
		for (Entity entity : entities)
		{
			const String name = MakeCopyName(scene, entity);
			const Entity copy = CopyEntity(edit, _workspace, entity, GetParent(scene, entity), _outError);
			if (copy.IsNull()) return {};

			Scene& changedScene = edit.Change(copy);
			if (!name.IsEmpty()) changedScene.store.Set(copy, NameComponent{ name });
			SetParent(changedScene, copy, GetParent(scene, entity), GetSiblingIndex(scene, entity) + 1);
			copies.Add(GetId(scene, copy));
		}
		_workspace.SelectEntities(copies);
		edit.Finish();
		return copies;
	}

	bool SetParent(Workspace& _workspace, EntityId _entity, EntityId _parent, String& _outError)
	{
		return SetParents(_workspace, { _entity }, _parent, _outError);
	}

	bool SetParents(Workspace& _workspace, const Array<EntityId>& _entities, EntityId _parent, String& _outError)
	{
		const Array<Entity> entities = FindTopmostToEdit(_workspace, _entities, _outError);
		if (entities.IsEmpty()) return false;
		const Entity parent = _parent.IsNull() ? Entity{} : FindToEdit(_workspace, _parent, _outError);
		if (parent.IsNull() && !_parent.IsNull()) return false;
		for (Entity entity : entities)
		{
			if (IsInside(_workspace.GetScene(), parent, entity)) return Fail(_outError, "an entity cannot be moved into itself or its children");
		}

		SceneEdit edit(_workspace, "Change Parent");
		for (Entity entity : entities) SetParent(edit.Change(entity), entity, parent);
		edit.Finish();
		return true;
	}

	bool RenameEntity(Workspace& _workspace, EntityId _entity, const String& _name, String& _outError)
	{
		const Entity entity = FindToEdit(_workspace, _entity, _outError);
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
		const Entity entity = FindToEdit(_workspace, _entity, _outError);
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
		const Entity entity = FindToEdit(_workspace, _entity, _outError);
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

	bool RemoveComponent(Workspace& _workspace, EntityId _entity, StringView _component, String& _outError)
	{
		const Entity entity = FindToEdit(_workspace, _entity, _outError);
		if (entity.IsNull()) return false;
		const ComponentType* type = FindOwnType(_workspace, entity, _component, _outError);
		if (type == nullptr) return false;
		if (type->isRequired) return Fail(_outError, "every entity needs a " + type->name);

		SceneEdit edit(_workspace, "Remove " + type->name);
		type->remove(edit.Change(entity).store, entity);
		edit.Finish();
		return true;
	}

	bool ReplaceComponent(Workspace& _workspace, EntityId _entity, StringView _from, StringView _to, String& _outError)
	{
		const Entity entity = FindToEdit(_workspace, _entity, _outError);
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
