#include "PropertyPanel.h"
#include "AssetBrowserPanel.h"

#include <algorithm>

#include "Daydream/Graphics/Resources/Material.h"
#include "Daydream/Scene/Components/ComponentRegistry.h"

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr float RowGap = 4.0f;

		std::string_view ToView(const String& _text)
		{
			return { _text.CStr(), _text.Size() };
		}

		// innerAngle은 Inner Angle로 보여 준다
		std::string ToLabel(const String& _name)
		{
			std::string label;
			for (char letter : ToView(_name))
			{
				if (label.empty() && letter >= 'a' && letter <= 'z')
				{
					letter -= 'a' - 'A';
				}
				else if (!label.empty() && letter >= 'A' && letter <= 'Z')
				{
					label += ' ';
				}
				label += letter;
			}
			return label;
		}

		void DrawLabel(Reverie::Context& _gui, std::string_view _label)
		{
			const Reverie::BoxScope box(_gui, { .width = Reverie::Size::Fixed(_gui.GetTheme().labelWidth), .style = { .clip = true } });
			Reverie::Text(_gui, _label);
		}

		// [라벨 | X 숫자 | Y 숫자 | Z 숫자]. 축의 이름을 누르면 _resetValue가 된다
		bool DrawVector3(Reverie::Context& _gui, std::string_view _label, Vector3& _value, Float32 _resetValue = 0.0f)
		{
			struct Axis
			{
				std::string_view name;
				std::string_view field;
				Float32& value;
				Reverie::Color color;
				Reverie::Color hovered;
			};
			const Axis axes[] =
			{
				{ "X", "##X", _value.x, Reverie::Color::FromBytes(146, 58, 54), Reverie::Color::FromBytes(172, 74, 68) },
				{ "Y", "##Y", _value.y, Reverie::Color::FromBytes(74, 118, 56), Reverie::Color::FromBytes(90, 142, 70) },
				{ "Z", "##Z", _value.z, Reverie::Color::FromBytes(54, 88, 146), Reverie::Color::FromBytes(68, 106, 172) },
			};

			bool isChanged = false;
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap, .alignY = Reverie::Align::Center });
			DrawLabel(_gui, _label);
			_gui.PushId(_label);
			for (const Axis& axis : axes)
			{
				const Reverie::BoxScope cell(_gui, { .width = Reverie::Size::Grow() });
				{
					Reverie::ThemeScope theme(_gui);
					theme->control = axis.color;
					theme->controlHovered = axis.hovered;
					theme->controlHeld = axis.color;
					if (Reverie::Button(_gui, axis.name, Reverie::Size::Fixed(20.0f)))
					{
						axis.value = _resetValue;
						isChanged = true;
					}
				}
				isChanged |= Reverie::DragFloat(_gui, axis.field, axis.value);
			}
			_gui.PopId();
			return isChanged;
		}

		bool DrawColor(Reverie::Context& _gui, std::string_view _label, Vector3& _color)
		{
			float rgb[3] = { _color.x, _color.y, _color.z };
			if (!Reverie::ColorEdit(_gui, _label, rgb)) return false;

			_color = Vector3(rgb[0], rgb[1], rgb[2]);
			return true;
		}

		bool DrawTransform(Reverie::Context& _gui, Transform& _transform)
		{
			bool isChanged = DrawVector3(_gui, "Position", _transform.position);
			isChanged |= DrawVector3(_gui, "Rotation", _transform.rotation);
			isChanged |= DrawVector3(_gui, "Scale", _transform.scale, 1.0f);
			return isChanged;
		}

		bool DrawAsset(Reverie::Context& _gui, std::string_view _label, AssetHandle& _handle, const Array<AssetMetadata>& _assets, AssetType _type)
		{
			int index = -1;
			for (UInt32 i = 0; i < _assets.Size() && index < 0; ++i)
			{
				if (_assets[i].handle == _handle)
				{
					index = static_cast<int>(i);
				}
			}

			const auto getName = [&_assets](int _index)
				{
					const String& name = _assets[static_cast<UInt32>(_index)].name;
					return name.IsEmpty() ? std::string_view("(Unnamed)") : ToView(name);
				};
			const bool isChosen = Reverie::Combo(_gui, _label, index, static_cast<int>(_assets.Size()), getName, { .hint = "None" });
			if (isChosen)
			{
				_handle = _assets[static_cast<UInt32>(index)].handle;
			}

			// 에셋 브라우저에서 끌어다 놓아도 된다
			const auto dropped = Reverie::DropTarget<AssetDrag>(_gui, [_type](const AssetDrag& _drag) { return _drag.type == _type; });
			if (dropped)
			{
				_handle = dropped->handle;
			}
			return isChosen || dropped;
		}
	}

	void PropertyPanel::OnGuiRender(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Properties", { .rect = { 330.0f, 80.0f, 390.0f, 380.0f }, .minSize = { 280.0f, 160.0f } });
		if (!window || selectedEntity == nullptr) return;

		// 콤보는 누르는 순간 열리므로 그때의 목록이면 늘 최신이다
		if (meshes.IsEmpty() || _gui.GetInput().IsPressed(Reverie::MouseButton::Left))
		{
			RefreshAssets();
		}

		const Reverie::ScrollScope list(_gui, "Fields", { .gap = RowGap });
		DrawName(_gui);
		DrawComponents(_gui);
		DrawAddComponent(_gui);
	}

	void PropertyPanel::DrawName(Reverie::Context& _gui)
	{
		_gui.PushId(selectedEntity->GetHandle().value);
		std::string name(ToView(selectedEntity->GetName()));
		if (Reverie::InputText(_gui, "Name", name))
		{
			selectedEntity->SetName(name.c_str());
		}
		_gui.PopId();
	}

	void PropertyPanel::DrawComponents(Reverie::Context& _gui)
	{
		// 다른 엔티티를 골라도 접은 것은 접힌 채로 있다
		for (const auto& component : selectedEntity->GetAllComponents())
		{
			const Reverie::SectionScope section(_gui, component->GetName(), { .gap = RowGap });
			if (section && DrawFields(_gui, component->GetFields()))
			{
				component->OnPropertyChanged();
			}
		}

		DreamECS::EntityStore& store = selectedEntity->GetScene()->store;
		const Entity entity = selectedEntity->GetHandle();
		const ComponentType* from = nullptr;
		const ComponentType* to = nullptr;
		for (const ComponentType& type : components.GetTypes())
		{
			if (!type.has(store, entity)) continue;

			const Reverie::SectionScope section(_gui, ToView(type.name), { .gap = RowGap });
			if (!section) continue;

			if (const ComponentType* chosen = DrawGroup(_gui, type))
			{
				from = &type;
				to = chosen;
			}
			DrawFields(_gui, type.getFields(store, entity));
		}

		if (to != nullptr)
		{
			ReplaceComponent(store, entity, *from, *to);
		}
	}

	const ComponentType* PropertyPanel::DrawGroup(Reverie::Context& _gui, const ComponentType& _type)
	{
		if (_type.group.IsEmpty()) return nullptr;

		const DreamECS::EntityStore& store = selectedEntity->GetScene()->store;
		const Entity entity = selectedEntity->GetHandle();
		int index = 0;
		Array<const ComponentType*> choices;
		for (const ComponentType& type : components.GetTypes())
		{
			if (type.group != _type.group) continue;

			if (&type == &_type)
			{
				index = static_cast<int>(choices.Size());
			}
			else if (type.has(store, entity)) continue;   // 이미 있는 것을 덮어쓰지 않는다

			choices.Add(&type);
		}

		_gui.PushId(entity.value);
		const auto getName = [&choices](int _index) { return ToView(choices[static_cast<UInt32>(_index)]->name); };
		const bool isChosen = Reverie::Combo(_gui, "Type", index, static_cast<int>(choices.Size()), getName);
		_gui.PopId();
		return isChosen ? choices[static_cast<UInt32>(index)] : nullptr;
	}

	bool PropertyPanel::DrawFields(Reverie::Context& _gui, const Array<Field>& _fields)
	{
		// 칸은 엔티티마다 달라야 편집하던 글자가 다른 엔티티로 넘어가지 않는다
		_gui.PushId(selectedEntity->GetHandle().value);
		bool isChanged = false;
		for (const Field& field : _fields)
		{
			isChanged |= DrawField(_gui, field);
		}
		_gui.PopId();
		return isChanged;
	}

	bool PropertyPanel::DrawField(Reverie::Context& _gui, const Field& _field)
	{
		switch (_field.type)
		{
		case FieldType::Float:     return Reverie::DragFloat(_gui, ToLabel(_field.name), *static_cast<Float32*>(_field.data), { .min = _field.min, .max = _field.max });
		case FieldType::Vector3:   return DrawVector3(_gui, ToLabel(_field.name), *static_cast<Vector3*>(_field.data));
		case FieldType::Transform: return DrawTransform(_gui, *static_cast<Transform*>(_field.data));
		case FieldType::Color:     return DrawColor(_gui, ToLabel(_field.name), *static_cast<Vector3*>(_field.data));
		case FieldType::Mesh:      return DrawAsset(_gui, "Mesh", *static_cast<AssetHandle*>(_field.data), meshes, AssetType::Mesh);
		case FieldType::Material:  return DrawAsset(_gui, "Material", *static_cast<AssetHandle*>(_field.data), materials, AssetType::Material);
		case FieldType::Texture:   return DrawAsset(_gui, ToLabel(_field.name), *static_cast<AssetHandle*>(_field.data), textures, AssetType::Texture2D);
		default:                   return false;   // String은 아직 고칠 수 없다
		}
	}

	bool PropertyPanel::CanAdd(const ComponentType& _type) const
	{
		const DreamECS::EntityStore& store = selectedEntity->GetScene()->store;
		for (const ComponentType& type : components.GetTypes())
		{
			const bool isSame = type.name == _type.name || (!type.group.IsEmpty() && type.group == _type.group);
			if (isSame && type.has(store, selectedEntity->GetHandle())) return false;
		}
		return true;
	}

	void PropertyPanel::DrawAddComponent(Reverie::Context& _gui)
	{
		const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .padding = Reverie::Padding::Symmetric(0.0f, RowGap), .alignX = Reverie::Align::Center });

		const Reverie::WidgetId buttonId = _gui.GetId("Add Component");
		const bool isOpened = Reverie::Button(_gui, "Add Component");
		if (isOpened)
		{
			componentQuery.clear();
			_gui.OpenPopup(_gui.GetId("Components"), _gui.GetLayoutRect(buttonId).value_or(Reverie::LayoutRect{}).rect);
		}

		const Reverie::PopupScope popup(_gui, "Components", { .minWidth = 220.0f, .maxHeight = 260.0f, .gap = 2.0f });
		if (!popup) return;

		if (isOpened)
		{
			_gui.SetFocus(_gui.GetId("##Search"));
		}
		(void)Reverie::InputText(_gui, "##Search", componentQuery, { .hint = "Search Component..." });
		Reverie::Separator(_gui);

		String query(componentQuery.c_str());
		query.ToLower();
		const auto isFound = [&query](String _name)
			{
				_name.ToLower();
				return _name.Contains(query);
			};

		for (const auto& [name, functions] : ComponentRegistry::GetComponentMap())
		{
			if (!isFound(name) || functions.hasFunc(selectedEntity)) continue;

			if (Reverie::MenuItem(_gui, ToView(name)))
			{
				functions.createFunc(selectedEntity);
			}
		}

		DreamECS::EntityStore& store = selectedEntity->GetScene()->store;
		const Entity entity = selectedEntity->GetHandle();
		for (const ComponentType& type : components.GetTypes())
		{
			if (!isFound(type.name) || !CanAdd(type)) continue;

			if (Reverie::MenuItem(_gui, ToView(type.name)))
			{
				type.add(store, entity);
			}
		}
	}

	void PropertyPanel::RefreshAssets()
	{
		const auto isBefore = [](const AssetMetadata& _a, const AssetMetadata& _b) { return ToView(_a.name) < ToView(_b.name); };
		meshes = AssetManager::GetAssetsByType(AssetType::Mesh);
		std::sort(meshes.begin(), meshes.end(), isBefore);
		materials = AssetManager::GetAssetsByType(AssetType::Material);
		std::sort(materials.begin(), materials.end(), isBefore);
		textures = AssetManager::GetAssetsByType(AssetType::Texture2D);
		std::sort(textures.begin(), textures.end(), isBefore);
	}
}
