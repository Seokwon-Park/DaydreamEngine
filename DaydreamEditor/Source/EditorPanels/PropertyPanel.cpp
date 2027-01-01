#include "PropertyPanel.h"
#include "AssetBrowserPanel.h"
#include "NameField.h"
#include "../Commands.h"
#include "../InputText.h"

#include "Daydream/Graphics/Resources/Material.h"

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr float RowGap = 4.0f;

		// innerAngle은 Inner Angle로 보여 준다
		String ToLabel(StringView _name)
		{
			String label;
			for (char letter : _name)
			{
				if (label.IsEmpty() && letter >= 'a' && letter <= 'z')
				{
					letter -= 'a' - 'A';
				}
				else if (!label.IsEmpty() && letter >= 'A' && letter <= 'Z')
				{
					label += ' ';
				}
				label += letter;
			}
			return label;
		}

		void DrawLabel(Reverie::Context& _gui, StringView _label)
		{
			const Reverie::BoxScope box(_gui, { .width = Reverie::Size::Fixed(_gui.GetTheme().labelWidth), .style = { .clip = true } });
			Reverie::Text(_gui, ToStdView(_label));
		}

		// [라벨 | X 숫자 | Y 숫자 | Z 숫자]. 축의 이름을 누르면 _resetValue가 된다
		bool DrawVector3(Reverie::Context& _gui, StringView _label, Vector3& _value, Float32 _resetValue = 0.0f)
		{
			struct Axis
			{
				const char* name;
				const char* field;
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
			_gui.PushId(ToStdView(_label));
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

		bool DrawColor(Reverie::Context& _gui, StringView _label, Vector3& _color)
		{
			float rgb[3] = { _color.x, _color.y, _color.z };
			if (!Reverie::ColorEdit(_gui, ToStdView(_label), rgb)) return false;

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

		bool DrawAsset(Reverie::Context& _gui, StringView _label, AssetHandle& _handle, const Array<AssetMetadata>& _assets, AssetType _type)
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
					return ToStdView(name.IsEmpty() ? "(Unnamed)" : StringView(name));
				};
			const bool isChosen = Reverie::Combo(_gui, ToStdView(_label), index, static_cast<int>(_assets.Size()), getName, { .hint = "None" });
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

		// 위젯은 복사본을 고친다. 씬은 명령만 고친다
		template<typename T, typename Widget>
		Optional<DataValue> EditCopy(const Field& _field, Widget&& _widget)
		{
			T value = *static_cast<const T*>(_field.data);
			if (!_widget(value)) return {};

			Field changed = _field;
			changed.data = &value;
			return WriteField(changed);
		}
	}

	void PropertyPanel::OnGuiRender(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Properties", { .rect = { 330.0f, 80.0f, 390.0f, 380.0f }, .minSize = { 280.0f, 160.0f } });
		selectedId = workspace.GetSelection();
		selectedEntity = FindEntity(workspace.GetShownScene(), selectedId);
		if (!window || selectedEntity.IsNull()) return;

		// 콤보는 누르는 순간 열리므로 그때의 목록이면 늘 최신이다
		if (meshes.IsEmpty() || _gui.GetInput().IsPressed(Reverie::MouseButton::Left))
		{
			RefreshAssets();
		}

		const Reverie::ScrollScope list(_gui, "Fields", { .gap = RowGap });
		if (const UInt32 count = static_cast<UInt32>(workspace.GetSelectedEntities().Size()); count > 1)
		{
			Reverie::TextWrapped(_gui, ToStdView(ToString(count) + " entities are selected. Only this one is shown and changed."), _gui.GetTheme().textDim);
		}
		if (workspace.IsPlaying()) Reverie::Text(_gui, "Playing. Stop to change values.", _gui.GetTheme().textDim);
		_gui.PushId(selectedId.value);   // 치던 글자가 다른 엔티티로 넘어가지 않는다
		(void)DrawNameField(_gui, "Name", workspace, selectedId);
		_gui.PopId();
		DrawComponents(_gui);
		DrawComponentMenu(_gui);
		if (!workspace.IsPlaying()) DrawAddComponent(_gui);
	}

	void PropertyPanel::DrawComponents(Reverie::Context& _gui)
	{
		const ComponentType* from = nullptr;
		const ComponentType* to = nullptr;
		for (const ComponentType& type : workspace.GetComponents().GetTypes())
		{
			if (!type.has(workspace.GetShownScene().store, selectedEntity)) continue;

			// 다른 엔티티를 골라도 접은 것은 접힌 채로 있다
			const Reverie::SectionScope section(_gui, ToStdView(type.name), { .gap = RowGap });
			if (_gui.IsRightClicked(section.GetId()))
			{
				menuType = &type;
				shouldOpenMenu = true;
			}
			if (!section) continue;

			if (const ComponentType* chosen = DrawGroup(_gui, type))
			{
				from = &type;
				to = chosen;
			}
			DrawFields(_gui, type);
		}

		String error;
		if (to != nullptr && !workspace.IsPlaying() && !ReplaceComponent(workspace, selectedId, from->name, to->name, error))
		{
			DAYDREAM_ERROR("Could not change the component: {}", error);
		}
	}

	const ComponentType* PropertyPanel::DrawGroup(Reverie::Context& _gui, const ComponentType& _type)
	{
		if (_type.group.IsEmpty()) return nullptr;

		const DreamECS::EntityStore& store = workspace.GetShownScene().store;
		int index = 0;
		Array<const ComponentType*> choices;
		for (const ComponentType& type : workspace.GetComponents().GetTypes())
		{
			if (type.group != _type.group) continue;

			if (&type == &_type)
			{
				index = static_cast<int>(choices.Size());
			}
			else if (type.has(store, selectedEntity)) continue;   // 이미 있는 것을 덮어쓰지 않는다

			choices.Add(&type);
		}

		_gui.PushId(selectedId.value);
		const auto getName = [&choices](int _index) { return ToStdView(choices[static_cast<UInt32>(_index)]->name); };
		const bool isChosen = Reverie::Combo(_gui, "Type", index, static_cast<int>(choices.Size()), getName);
		_gui.PopId();
		return isChosen ? choices[static_cast<UInt32>(index)] : nullptr;
	}

	void PropertyPanel::DrawFields(Reverie::Context& _gui, const ComponentType& _type)
	{
		// 칸은 엔티티마다 달라야 편집하던 글자가 다른 엔티티로 넘어가지 않는다
		_gui.PushId(selectedId.value);
		// getFields는 쓸 수 있는 주소를 주지만 여기서는 읽기만 한다
		DreamECS::EntityStore& store = const_cast<DreamECS::EntityStore&>(workspace.GetShownScene().store);
		for (const Field& field : _type.getFields(store, selectedEntity))
		{
			const Optional<DataValue> value = DrawField(_gui, field);
			if (!value || workspace.IsPlaying()) continue;   // 플레이 중에는 보기만 한다

			workspace.SetEditSource(GetEditingWidget(_gui));
			String error;
			if (!SetField(workspace, selectedId, _type.name, field.name, *value, error))
			{
				DAYDREAM_ERROR("Could not change the value: {}", error);
			}
		}
		_gui.PopId();
	}

	Optional<DataValue> PropertyPanel::DrawField(Reverie::Context& _gui, const Field& _field)
	{
		const String label = ToLabel(_field.name);
		const auto drawAsset = [&](StringView _label, const Array<AssetMetadata>& _assets, AssetType _type)
			{
				return EditCopy<AssetHandle>(_field, [&](AssetHandle& _value) { return DrawAsset(_gui, _label, _value, _assets, _type); });
			};
		switch (_field.type)
		{
		case FieldType::Float:     return EditCopy<Float32>(_field, [&](Float32& _value) { return Reverie::DragFloat(_gui, ToStdView(label), _value, { .min = _field.min, .max = _field.max }); });
		case FieldType::Vector3:   return EditCopy<Vector3>(_field, [&](Vector3& _value) { return DrawVector3(_gui, label, _value); });
		case FieldType::Transform: return EditCopy<Transform>(_field, [&](Transform& _value) { return DrawTransform(_gui, _value); });
		case FieldType::Color:     return EditCopy<Vector3>(_field, [&](Vector3& _value) { return DrawColor(_gui, label, _value); });
		case FieldType::Mesh:      return drawAsset("Mesh", meshes, AssetType::Mesh);
		case FieldType::Material:  return drawAsset("Material", materials, AssetType::Material);
		case FieldType::Texture:   return drawAsset(label, textures, AssetType::Texture2D);
		default:                   return {};   // String은 아직 고칠 수 없다
		}
	}

	void PropertyPanel::DrawComponentMenu(Reverie::Context& _gui)
	{
		if (shouldOpenMenu)
		{
			_gui.OpenPopup(_gui.GetId("Component Menu"));
			shouldOpenMenu = false;
		}

		const Reverie::PopupScope popup(_gui, "Component Menu", { .minWidth = 180.0f });
		if (!popup) return;

		if (Reverie::MenuItem(_gui, "Remove Component", { .enabled = !menuType->isRequired && !workspace.IsPlaying() }))
		{
			String error;
			if (!RemoveComponent(workspace, selectedId, menuType->name, error)) DAYDREAM_ERROR("Could not remove the component: {}", error);
		}
	}

	void PropertyPanel::DrawAddComponent(Reverie::Context& _gui)
	{
		const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .padding = Reverie::Padding::Symmetric(0.0f, RowGap), .alignX = Reverie::Align::Center });

		const Reverie::WidgetId buttonId = _gui.GetId("Add Component");
		const bool isOpened = Reverie::Button(_gui, "Add Component");
		if (isOpened)
		{
			componentQuery.Clear();
			_gui.OpenPopup(_gui.GetId("Components"), _gui.GetLayoutRect(buttonId).value_or(Reverie::LayoutRect{}).rect);
		}

		const Reverie::PopupScope popup(_gui, "Components", { .minWidth = 220.0f, .maxHeight = 260.0f, .gap = 2.0f });
		if (!popup) return;

		if (isOpened)
		{
			_gui.SetFocus(_gui.GetId("##Search"));
		}
		(void)InputText(_gui, "##Search", componentQuery, { .hint = "Search Component..." });
		Reverie::Separator(_gui);

		String query = componentQuery;
		query.ToLower();
		const auto isFound = [&query](String _name)
			{
				_name.ToLower();
				return _name.Contains(query);
			};

		String error;
		for (const ComponentType& type : workspace.GetComponents().GetTypes())
		{
			if (!isFound(type.name) || !CanAddComponent(workspace, selectedId, type.name, error)) continue;

			if (Reverie::MenuItem(_gui, ToStdView(type.name)))
			{
				if (!AddComponent(workspace, selectedId, type.name, error)) DAYDREAM_ERROR("Could not add the component: {}", error);
			}
		}
	}

	void PropertyPanel::RefreshAssets()
	{
		const auto isBefore = [](const AssetMetadata& _a, const AssetMetadata& _b) { return _a.name < _b.name; };
		meshes = assetManager.GetAssetsByType(AssetType::Mesh);
		DreamTL::Sort(meshes.begin(), meshes.end(), isBefore);
		materials = assetManager.GetAssetsByType(AssetType::Material);
		DreamTL::Sort(materials.begin(), materials.end(), isBefore);
		textures = assetManager.GetAssetsByType(AssetType::Texture2D);
		DreamTL::Sort(textures.begin(), textures.end(), isBefore);
	}
}
