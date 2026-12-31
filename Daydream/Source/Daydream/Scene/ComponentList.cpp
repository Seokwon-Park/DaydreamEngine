#include "DaydreamPCH.h"
#include "ComponentList.h"

#include "Components/CameraComponent.h"
#include "Components/LightComponents.h"
#include "Components/MeshRendererComponent.h"
#include "Components/SkyComponent.h"
#include "Components/SpinComponent.h"
#include "Components/TransformComponent.h"

namespace Daydream
{
	namespace
	{
		template<typename T>
		void Copy(const Field& _from, const Field& _to)
		{
			*static_cast<T*>(_to.data) = *static_cast<const T*>(_from.data);
		}

		void CopyValue(const Field& _from, const Field& _to)
		{
			switch (_from.type)
			{
			case FieldType::Float:     Copy<Float32>(_from, _to); break;
			case FieldType::Vector3:
			case FieldType::Color:     Copy<Vector3>(_from, _to); break;
			case FieldType::Transform: Copy<Transform>(_from, _to); break;
			case FieldType::String:    Copy<String>(_from, _to); break;
			case FieldType::Texture:
			case FieldType::Mesh:
			case FieldType::Material:  Copy<AssetHandle>(_from, _to); break;
			case FieldType::FieldTypeMax: break;
			}
		}
	}

	const ComponentType* ComponentList::Find(StringView _name) const
	{
		for (const ComponentType& type : types)
		{
			if (type.name == _name) return &type;
		}
		return nullptr;
	}

	void ReplaceComponent(DreamECS::EntityStore& _store, DreamECS::Entity _entity, const ComponentType& _from, const ComponentType& _to)
	{
		if (&_from == &_to) return;

		_to.add(_store, _entity);
		const Array<Field> newFields = _to.getFields(_store, _entity);
		for (const Field& oldField : _from.getFields(_store, _entity))
		{
			for (const Field& newField : newFields)
			{
				if (oldField.name == newField.name && oldField.type == newField.type)
				{
					CopyValue(oldField, newField);
				}
			}
		}
		_from.remove(_store, _entity);
	}

	void AddEngineComponents(ComponentList& _components)
	{
		_components.Add<TransformComponent>("Transform").isRequired = true;
		_components.Add<MeshRendererComponent>("MeshRenderer");
		_components.Add<CameraComponent>("Camera");
		_components.Add("DirectionalLight", DirectionalLightComponent{}, "Light");
		_components.Add("PointLight", PointLightComponent{}, "Light");
		_components.Add("SpotLight", SpotLightComponent{}, "Light");
		_components.Add("Sky", CreateDefaultSky());
		_components.Add<SpinComponent>("Spin");
	}
}
