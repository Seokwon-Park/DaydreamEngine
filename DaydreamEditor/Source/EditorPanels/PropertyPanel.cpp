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

		constexpr const char* MixedText = "\xE2\x80\x94";   // —. 엔티티마다 값이 다르다

		// _field에서 따로 고칠 수 있는 부분마다 값이 다른지. Vector3은 x, y, z, Transform은 position, rotation, scale의 순서로 셋씩이고 나머지는 하나다
		void AddDifferences(const Field& _field, const Field& _other, Array<bool>& _mixed)
		{
			const auto addVector = [&_mixed](UInt32 _first, const Vector3& _a, const Vector3& _b)
				{
					_mixed[_first] |= _a.x != _b.x;
					_mixed[_first + 1] |= _a.y != _b.y;
					_mixed[_first + 2] |= _a.z != _b.z;
				};
			switch (_field.type)
			{
			case FieldType::Vector3:
				addVector(0, *static_cast<const Vector3*>(_field.data), *static_cast<const Vector3*>(_other.data));
				break;
			case FieldType::Transform:
			{
				const Transform& a = *static_cast<const Transform*>(_field.data);
				const Transform& b = *static_cast<const Transform*>(_other.data);
				addVector(0, a.position, b.position);
				addVector(3, a.rotation, b.rotation);
				addVector(6, a.scale, b.scale);
				break;
			}
			default:
				_mixed[0] |= !(WriteField(_field) == WriteField(_other));
				break;
			}
		}

		// [라벨 | X 숫자 | Y 숫자 | Z 숫자]. 축의 이름을 누르면 _resetValue가 된다. 바꿨으면 [null, 2, null]처럼 바꾼 축만 있는 목록
		Optional<DataValue> DrawVector3(Reverie::Context& _gui, StringView _label, Vector3 _value, const bool* _mixed, Float32 _resetValue = 0.0f)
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

			bool isAnyChanged = false;
			DataValue changed = DataValue::MakeList();
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap, .alignY = Reverie::Align::Center });
			DrawLabel(_gui, _label);
			_gui.PushId(ToStdView(_label));
			for (UInt32 i = 0; i < 3; i++)
			{
				const Axis& axis = axes[i];
				bool isChanged = false;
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
				isChanged |= Reverie::DragFloat(_gui, axis.field, axis.value, { .mixed = _mixed[i] && !isChanged });
				changed.Add(isChanged ? DataValue(axis.value) : DataValue());
				isAnyChanged |= isChanged;
			}
			_gui.PopId();
			if (!isAnyChanged) return {};
			return changed;
		}

		bool DrawColor(Reverie::Context& _gui, StringView _label, Vector3& _color, bool _isMixed)
		{
			float rgb[3] = { _color.x, _color.y, _color.z };
			if (!Reverie::ColorEdit(_gui, ToStdView(_label), rgb, { .mixed = _isMixed })) return false;

			_color = Vector3(rgb[0], rgb[1], rgb[2]);
			return true;
		}

		Optional<DataValue> DrawTransform(Reverie::Context& _gui, const Transform& _transform, const bool* _mixed)
		{
			DataValue changed;
			if (const auto value = DrawVector3(_gui, "Position", _transform.position, _mixed)) changed.Set("position", *value);
			if (const auto value = DrawVector3(_gui, "Rotation", _transform.rotation, _mixed + 3)) changed.Set("rotation", *value);
			if (const auto value = DrawVector3(_gui, "Scale", _transform.scale, _mixed + 6, 1.0f)) changed.Set("scale", *value);
			if (changed.IsNull()) return {};
			return changed;
		}

		bool DrawAsset(Reverie::Context& _gui, StringView _label, AssetHandle& _handle, const Array<AssetMetadata>& _assets, AssetType _type, bool _isMixed)
		{
			int index = -1;
			for (UInt32 i = 0; i < _assets.Size() && index < 0 && !_isMixed; ++i)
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
			const bool isChosen = Reverie::Combo(_gui, ToStdView(_label), index, static_cast<int>(_assets.Size()), getName, { .hint = _isMixed ? MixedText : "None" });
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
		selectedIds.Clear();
		selectedEntities.Clear();
		selectionKey = 0;
		for (EntityId id : workspace.GetSelectedEntities())
		{
			const Entity entity = FindEntity(workspace.GetShownScene(), id);
			if (entity.IsNull()) continue;   // 플레이하는 동안 없어졌다
			selectedIds.Add(id);
			selectedEntities.Add(entity);
			selectionKey = (selectionKey ^ id.value) * 1099511628211ull;
		}
		if (!window || selectedEntities.IsEmpty()) return;

		// 콤보는 누르는 순간 열리므로 그때의 목록이면 늘 최신이다
		if (meshes.IsEmpty() || _gui.GetInput().IsPressed(Reverie::MouseButton::Left))
		{
			RefreshAssets();
		}

		const Reverie::ScrollScope list(_gui, "Fields", { .gap = RowGap });
		const bool isSingle = selectedEntities.Size() == 1;
		if (!isSingle)
		{
			bool isHidden = false;
			for (const ComponentType& type : workspace.GetComponents().GetTypes()) isHidden |= HasAny(type) && !HasAll(type);
			const String text = ToString(selectedEntities.Size()) + " entities are selected. A change goes to all of them." + (isHidden ? " Components that only some of them have are hidden." : "");
			Reverie::TextWrapped(_gui, ToStdView(text), _gui.GetTheme().textDim);
		}
		if (workspace.IsPlaying()) Reverie::Text(_gui, "Playing. Stop to change values.", _gui.GetTheme().textDim);
		if (isSingle)
		{
			_gui.PushId(selectionKey);
			(void)DrawNameField(_gui, "Name", workspace, selectedIds[0]);
			_gui.PopId();
		}
		DrawComponents(_gui);
		DrawComponentMenu(_gui);
		if (!workspace.IsPlaying()) DrawAddComponent(_gui);
	}

	bool PropertyPanel::HasAll(const ComponentType& _type) const
	{
		for (Entity entity : selectedEntities)
		{
			if (!_type.has(workspace.GetShownScene().store, entity)) return false;
		}
		return true;
	}

	bool PropertyPanel::HasAny(const ComponentType& _type) const
	{
		for (Entity entity : selectedEntities)
		{
			if (_type.has(workspace.GetShownScene().store, entity)) return true;
		}
		return false;
	}

	void PropertyPanel::DrawComponents(Reverie::Context& _gui)
	{
		const ComponentType* from = nullptr;
		const ComponentType* to = nullptr;
		for (const ComponentType& type : workspace.GetComponents().GetTypes())
		{
			if (!HasAll(type)) continue;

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
		if (to != nullptr && !workspace.IsPlaying() && !ReplaceComponents(workspace, selectedIds, from->name, to->name, error))
		{
			DAYDREAM_ERROR("Could not change the component: {}", error);
		}
	}

	const ComponentType* PropertyPanel::DrawGroup(Reverie::Context& _gui, const ComponentType& _type)
	{
		if (_type.group.IsEmpty()) return nullptr;

		int index = 0;
		Array<const ComponentType*> choices;
		for (const ComponentType& type : workspace.GetComponents().GetTypes())
		{
			if (type.group != _type.group) continue;

			if (&type == &_type)
			{
				index = static_cast<int>(choices.Size());
			}
			else if (HasAny(type)) continue;   // 이미 있는 것을 덮어쓰지 않는다

			choices.Add(&type);
		}

		_gui.PushId(selectionKey);
		const auto getName = [&choices](int _index) { return ToStdView(choices[static_cast<UInt32>(_index)]->name); };
		const bool isChosen = Reverie::Combo(_gui, "Type", index, static_cast<int>(choices.Size()), getName);
		_gui.PopId();
		return isChosen ? choices[static_cast<UInt32>(index)] : nullptr;
	}

	void PropertyPanel::DrawFields(Reverie::Context& _gui, const ComponentType& _type)
	{
		// 칸은 엔티티마다 달라야 편집하던 글자가 다른 엔티티로 넘어가지 않는다
		_gui.PushId(selectionKey);
		// getFields는 쓸 수 있는 주소를 주지만 여기서는 읽기만 한다
		DreamECS::EntityStore& store = const_cast<DreamECS::EntityStore&>(workspace.GetShownScene().store);
		const Array<Field> fields = _type.getFields(store, selectedEntities.Last());
		// 명령이 값을 바꾸기 전에 모두 비교해 둔다
		Array<Array<bool>> mixed;
		for (const Field& field : fields) mixed.Add(Array<bool>()).Resize(field.type == FieldType::Transform ? 9 : field.type == FieldType::Vector3 ? 3 : 1, false);
		for (UInt32 i = 0; i + 1 < selectedEntities.Size(); i++)
		{
			const Array<Field> others = _type.getFields(store, selectedEntities[i]);
			for (UInt32 j = 0; j < fields.Size(); j++) AddDifferences(fields[j], others[j], mixed[j]);
		}

		for (UInt32 i = 0; i < fields.Size(); i++)
		{
			const Field& field = fields[i];
			const Optional<DataValue> value = DrawField(_gui, field, mixed[i]);
			if (!value || workspace.IsPlaying()) continue;   // 플레이 중에는 보기만 한다

			workspace.SetEditSource(GetEditingWidget(_gui));
			String error;
			if (!SetFields(workspace, selectedIds, _type.name, field.name, *value, error))
			{
				DAYDREAM_ERROR("Could not change the value: {}", error);
			}
		}
		_gui.PopId();
	}

	Optional<DataValue> PropertyPanel::DrawField(Reverie::Context& _gui, const Field& _field, const Array<bool>& _mixed)
	{
		const String label = ToLabel(_field.name);
		const auto drawAsset = [&](StringView _label, const Array<AssetMetadata>& _assets, AssetType _type)
			{
				return EditCopy<AssetHandle>(_field, [&](AssetHandle& _value) { return DrawAsset(_gui, _label, _value, _assets, _type, _mixed[0]); });
			};
		switch (_field.type)
		{
		case FieldType::Float:     return EditCopy<Float32>(_field, [&](Float32& _value) { return Reverie::DragFloat(_gui, ToStdView(label), _value, { .min = _field.min, .max = _field.max, .mixed = _mixed[0] }); });
		case FieldType::Vector3:   return DrawVector3(_gui, label, *static_cast<const Vector3*>(_field.data), _mixed.Data());
		case FieldType::Transform: return DrawTransform(_gui, *static_cast<const Transform*>(_field.data), _mixed.Data());
		case FieldType::Color:     return EditCopy<Vector3>(_field, [&](Vector3& _value) { return DrawColor(_gui, label, _value, _mixed[0]); });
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
			if (!RemoveComponents(workspace, selectedIds, menuType->name, error)) DAYDREAM_ERROR("Could not remove the component: {}", error);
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
			if (!isFound(type.name) || !CanAddComponents(workspace, selectedIds, type.name, error)) continue;

			if (Reverie::MenuItem(_gui, ToStdView(type.name)))
			{
				if (!AddComponents(workspace, selectedIds, type.name, error)) DAYDREAM_ERROR("Could not add the component: {}", error);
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
