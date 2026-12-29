#include "DaydreamPCH.h"
#include "SceneFile.h"

#include <cmath>

#include "Daydream/Asset/AssetHandle.h"
#include "Components/UnknownComponents.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 SceneVersion = 1;

		bool Fail(String& _outError, StringView _message)
		{
			_outError = _message;
			return false;
		}

		// A Write and a Read for every C++ type that a field can have. Read changes _outValue only if it succeeds.

		DataValue Write(Float32 _value) { return _value; }
		DataValue Write(const String& _value) { return _value; }
		DataValue Write(const Vector3& _value) { return DataValue::MakeList({ _value.x, _value.y, _value.z }); }
		DataValue Write(AssetHandle _value) { return _value.IsValid() ? DataValue(_value.ToString()) : DataValue(); }

		DataValue Write(const Transform& _value)
		{
			DataValue data;
			data.Set("position", Write(_value.position));
			data.Set("rotation", Write(_value.rotation));
			data.Set("scale", Write(_value.scale));
			return data;
		}

		bool Read(const DataValue& _data, Float32& _outValue, String& _outError)
		{
			if (_data.GetType() != DataValue::Type::Number) return Fail(_outError, " must be a number");
			if (!std::isfinite(_data.AsFloat())) return Fail(_outError, " is too big");
			_outValue = _data.AsFloat();
			return true;
		}

		bool Read(const DataValue& _data, String& _outValue, String& _outError)
		{
			if (_data.GetType() != DataValue::Type::String) return Fail(_outError, " must be a text");
			_outValue = _data.AsString();
			return true;
		}

		bool Read(const DataValue& _data, Vector3& _outValue, String& _outError)
		{
			if (_data.GetType() != DataValue::Type::List || _data.GetSize() != 3) return Fail(_outError, " must be a list of 3 numbers");
			Vector3 value;
			if (!Read(_data.At(0), value.x, _outError) || !Read(_data.At(1), value.y, _outError) || !Read(_data.At(2), value.z, _outError))
			{
				return Fail(_outError, " must be a list of 3 numbers");
			}
			_outValue = value;
			return true;
		}

		bool Read(const DataValue& _data, AssetHandle& _outValue, String& _outError)
		{
			if (_data.IsNull())
			{
				_outValue = AssetHandle();
				return true;
			}
			if (_data.GetType() != DataValue::Type::String || !AssetHandle::Parse(_data.AsString(), _outValue))
			{
				return Fail(_outError, " must be the handle of an asset or null");
			}
			return true;
		}

		bool Read(const DataValue& _data, Transform& _outValue, String& _outError)
		{
			if (_data.GetType() != DataValue::Type::Object) return Fail(_outError, " must be an object");
			Transform value;
			for (UInt32 i = 0; i < _data.GetSize(); i++)
			{
				const String& key = _data.GetKey(i);
				Vector3* part = key == "position" ? &value.position : key == "rotation" ? &value.rotation : key == "scale" ? &value.scale : nullptr;
				if (part == nullptr) return Fail(_outError, "." + key + " is not a part of a transform");
				if (!Read(_data.At(i), *part, _outError))
				{
					_outError = "." + key + _outError;
					return false;
				}
			}
			_outValue = value;
			return true;
		}

		// Calls _function with the value of the field, which has its real C++ type.
		template<typename Function>
		auto Visit(const Field& _field, Function&& _function)
		{
			switch (_field.type)
			{
			case FieldType::Float:     return _function(*static_cast<Float32*>(_field.data));
			case FieldType::Vector3:
			case FieldType::Color:     return _function(*static_cast<Vector3*>(_field.data));
			case FieldType::Transform: return _function(*static_cast<Transform*>(_field.data));
			case FieldType::String:    return _function(*static_cast<String*>(_field.data));
			case FieldType::Texture:
			case FieldType::Mesh:
			case FieldType::Material:  return _function(*static_cast<AssetHandle*>(_field.data));
			case FieldType::FieldTypeMax: break;
			}
			DAYDREAM_CORE_ASSERT(false, "Unknown field type!");
			return decltype(_function(*static_cast<Float32*>(_field.data)))();
		}

		// With _isCheck the fields stay as they are.
		bool ReadFields(const DataValue& _data, const Array<Field>& _fields, bool _isCheck, String& _outError)
		{
			for (const Field& field : _fields)
			{
				if (!_data.Contains(field.name)) continue;

				const bool isRead = Visit(field, [&]<typename T>(T& _value)
					{
						T checked;
						return Read(_data.Find(field.name), _isCheck ? checked : _value, _outError);
					});
				if (!isRead)
				{
					_outError = "." + field.name + _outError;
					return false;
				}
			}
			return true;
		}

		// Without a _parent the data has none.
		DataValue WriteEntityData(const Scene& _scene, Entity _entity, Entity _parent, const ComponentList& _components)
		{
			DataValue data;
			data.Set("id", GetId(_scene, _entity).ToString());
			if (const NameComponent* name = _scene.store.Find<NameComponent>(_entity); name != nullptr && !name->name.IsEmpty())
			{
				data.Set("name", name->name);
			}
			if (!_parent.IsNull()) data.Set("parent", GetId(_scene, _parent).ToString());

			DataValue components = DataValue::MakeObject();
			for (const ComponentType& type : _components.GetTypes())
			{
				if (type.has(_scene.store, _entity)) components.Set(type.name, WriteComponent(_scene.store, _entity, type));
			}
			if (const UnknownComponents* unknown = _scene.store.Find<UnknownComponents>(_entity))
			{
				for (UInt32 i = 0; i < unknown->components.GetSize(); i++)
				{
					components.TryAdd(unknown->components.GetKey(i), unknown->components.At(i));
				}
			}
			data.Set("components", Move(components));
			return data;
		}

		// The entity first, then its children, so a parent always comes before its children.
		void WriteEntities(const Scene& _scene, Entity _entity, const ComponentList& _components, DataValue& _outEntities)
		{
			_outEntities.Add(WriteEntityData(_scene, _entity, GetParent(_scene, _entity), _components));
			for (Entity child : _scene.store.Find<HierarchyComponent>(_entity)->children)
			{
				WriteEntities(_scene, child, _components, _outEntities);
			}
		}

		// After it the entity has the components in _data and no others. Those that are the same already are not touched.
		bool ReadComponents(const DataValue& _data, const ComponentList& _components, Scene& _scene, Entity _entity, String& _outError)
		{
			if (_data.GetType() != DataValue::Type::Object) return Fail(_outError, " must be an object");

			for (const ComponentType& type : _components.GetTypes())
			{
				if (!_data.Contains(type.name)) type.remove(_scene.store, _entity);
			}

			UnknownComponents unknown;
			for (UInt32 i = 0; i < _data.GetSize(); i++)
			{
				const String& name = _data.GetKey(i);
				if (const ComponentType* type = _components.Find(name))
				{
					if (type->has(_scene.store, _entity) && WriteComponent(_scene.store, _entity, *type) == _data.At(i)) continue;
					if (!ReadComponent(_data.At(i), *type, _scene.store, _entity, _outError))
					{
						_outError = "." + name + _outError;
						return false;
					}
					continue;
				}

				unknown.components.Set(name, _data.At(i));
			}

			if (unknown.components.IsNull()) _scene.store.Remove<UnknownComponents>(_entity);
			else _scene.store.Set(_entity, Move(unknown));
			return true;
		}

		// Everything except the parent, which can come later in the file.
		bool ReadNewEntity(const DataValue& _data, const ComponentList& _components, Scene& _scene, Entity& _outEntity, String& _outError)
		{
			if (_data.GetType() != DataValue::Type::Object) return Fail(_outError, " must be an object");
			for (UInt32 i = 0; i < _data.GetSize(); i++)
			{
				const String& key = _data.GetKey(i);
				if (key != "id" && key != "name" && key != "parent" && key != "components") return Fail(_outError, "." + key + " is unknown");
			}

			EntityId id;
			if (!EntityId::Parse(_data.Find("id").AsString(), id)) return Fail(_outError, ".id must be 16 digits from 0 to f");
			if (!FindEntity(_scene, id).IsNull()) return Fail(_outError, ".id is used twice");

			String name;
			if (_data.Contains("name") && !Read(_data.Find("name"), name, _outError))
			{
				_outError = ".name" + _outError;
				return false;
			}

			_outEntity = CreateEntity(_scene, name, id);
			const DataValue components = _data.Contains("components") ? _data.Find("components") : DataValue::MakeObject();
			if (!ReadComponents(components, _components, _scene, _outEntity, _outError))
			{
				_outError = ".components" + _outError;
				return false;
			}
			return true;
		}

		// SetParent would search the list of all entities for each of them, so this fills in the hierarchy itself.
		bool ReadHierarchy(const DataValue& _entities, const Array<Entity>& _created, Scene& _scene, String& _outError)
		{
			_scene.rootEntities.Clear();
			for (UInt32 i = 0; i < _created.Size(); i++)
			{
				const DataValue& parentData = _entities.At(i).Find("parent");
				if (parentData.IsNull())
				{
					_scene.rootEntities.Add(_created[i]);
					continue;
				}

				EntityId parentId;
				const Entity parent = EntityId::Parse(parentData.AsString(), parentId) ? FindEntity(_scene, parentId) : Entity{};
				if (parent.IsNull()) return Fail(_outError, "[" + ToString(i) + "].parent must be the ID of an entity in this scene");
				_scene.store.Find<HierarchyComponent>(_created[i])->parent = parent;
				_scene.store.Find<HierarchyComponent>(parent)->children.Add(_created[i]);
			}

			// Entities that are inside themselves can't be reached from the top
			Array<Entity> reached = _scene.rootEntities;
			for (UInt32 i = 0; i < reached.Size(); i++)
			{
				const Array<Entity>& children = _scene.store.Find<HierarchyComponent>(reached[i])->children;
				for (Entity child : children) reached.Add(child);
			}
			if (reached.Size() == _created.Size()) return true;

			for (Entity entity : reached) _scene.entitiesById.Remove(GetId(_scene, entity));
			for (UInt32 i = 0; i < _created.Size(); i++)
			{
				if (!FindEntity(_scene, GetId(_scene, _created[i])).IsNull()) return Fail(_outError, "[" + ToString(i) + "].parent is inside the entity itself");
			}
			return false;
		}
	}

	DataValue WriteScene(const Scene& _scene, const ComponentList& _components)
	{
		DataValue entities = DataValue::MakeList();
		for (Entity root : _scene.rootEntities) WriteEntities(_scene, root, _components, entities);

		DataValue data;
		data.Set("version", SceneVersion);
		data.Set("name", _scene.name);
		data.Set("entities", Move(entities));
		return data;
	}

	bool ReadScene(const DataValue& _data, const ComponentList& _components, Scene& _outScene, String& _outError)
	{
		if (_data.GetType() != DataValue::Type::Object) return Fail(_outError, "a scene must be an object");
		if (_data.Find("version").AsUInt() != SceneVersion) return Fail(_outError, "version must be " + ToString(SceneVersion));
		for (UInt32 i = 0; i < _data.GetSize(); i++)
		{
			const String& key = _data.GetKey(i);
			if (key != "version" && key != "name" && key != "entities") return Fail(_outError, key + " is unknown");
		}

		Scene scene;
		if (!Read(_data.Find("name"), scene.name, _outError))
		{
			_outError = "name" + _outError;
			return false;
		}

		const DataValue& entities = _data.Find("entities");
		if (entities.GetType() != DataValue::Type::List) return Fail(_outError, "entities must be a list");

		Array<Entity> created;
		created.Reserve(entities.GetSize());
		for (UInt32 i = 0; i < entities.GetSize(); i++)
		{
			Entity entity;
			if (!ReadNewEntity(entities.At(i), _components, scene, entity, _outError))
			{
				_outError = "entities[" + ToString(i) + "]" + _outError;
				return false;
			}
			if (const UnknownComponents* unknown = scene.store.Find<UnknownComponents>(entity))
			{
				for (UInt32 k = 0; k < unknown->components.GetSize(); k++)
				{
					DAYDREAM_CORE_WARN("[Scene] The component {} of {} is unknown. It is kept, but does nothing.", unknown->components.GetKey(k), GetDisplayName(scene, entity));
				}
			}
			created.Add(entity);
		}
		if (!ReadHierarchy(entities, created, scene, _outError))
		{
			_outError = "entities" + _outError;
			return false;
		}

		_outScene = Move(scene);
		return true;
	}

	DataValue WriteEntity(const Scene& _scene, Entity _entity, const ComponentList& _components)
	{
		return WriteEntityData(_scene, _entity, Entity{}, _components);
	}

	bool ReadEntity(const DataValue& _data, const ComponentList& _components, Scene& _scene, String& _outError)
	{
		if (_data.Contains("parent")) return Fail(_outError, ".parent can't be read here, use SetParent");

		// Everything that can be wrong with the data shows up in a scene of its own. What comes out of it has every field, so it can be compared.
		Scene checkedScene;
		Entity checkedEntity;
		if (!ReadNewEntity(_data, _components, checkedScene, checkedEntity, _outError)) return false;
		const DataValue data = WriteEntity(checkedScene, checkedEntity, _components);

		const EntityId id = GetId(checkedScene, checkedEntity);
		Entity entity = FindEntity(_scene, id);
		if (entity.IsNull()) entity = CreateEntity(_scene, "", id);

		if (const NameComponent* name = checkedScene.store.Find<NameComponent>(checkedEntity)) _scene.store.Set(entity, *name);
		else _scene.store.Remove<NameComponent>(entity);

		const bool isRead = ReadComponents(data.Find("components"), _components, _scene, entity, _outError);
		DAYDREAM_CORE_ASSERT(isRead, "The components were read once already!");
		return isRead;
	}

	DataValue WriteComponent(const DreamECS::EntityStore& _store, Entity _entity, const ComponentType& _type)
	{
		// getFields gives addresses to write to, but they are only read here
		DreamECS::EntityStore& store = const_cast<DreamECS::EntityStore&>(_store);

		DataValue data = DataValue::MakeObject();
		for (const Field& field : _type.getFields(store, _entity))
		{
			data.Set(field.name, WriteField(field));
		}
		return data;
	}

	DataValue WriteField(const Field& _field)
	{
		return Visit(_field, [](const auto& _value) { return Write(_value); });
	}

	bool ReadField(const DataValue& _data, const Field& _field, String& _outError)
	{
		return Visit(_field, [&](auto& _value) { return Read(_data, _value, _outError); });
	}

	bool ReadComponent(const DataValue& _data, const ComponentType& _type, DreamECS::EntityStore& _store, Entity _entity, String& _outError)
	{
		if (_data.GetType() != DataValue::Type::Object) return Fail(_outError, " must be an object");

		const bool isNew = !_type.has(_store, _entity);
		if (isNew) _type.add(_store, _entity);
		if (!ReadFields(_data, _type.getFields(_store, _entity), true, _outError))
		{
			if (isNew) _type.remove(_store, _entity);
			return false;
		}

		if (!isNew) _type.add(_store, _entity);
		const Array<Field> fields = _type.getFields(_store, _entity);
		ReadFields(_data, fields, false, _outError);

		for (UInt32 i = 0; i < _data.GetSize(); i++)
		{
			bool isKnown = false;
			for (const Field& field : fields) isKnown |= field.name == _data.GetKey(i);
			if (!isKnown) DAYDREAM_CORE_WARN("[Scene] {} has no field {}. It is ignored.", _type.name, _data.GetKey(i));
		}
		return true;
	}
}
