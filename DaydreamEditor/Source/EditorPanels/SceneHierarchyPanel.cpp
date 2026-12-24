#include "SceneHierarchyPanel.h"

#include <variant>

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		struct EntityDrag
		{
			Entity entity;
		};

		// 이름은 겹칠 수 있고 바뀌기도 하므로 핸들을 ID로 쓴다
		std::string GetLabel(const Scene& _scene, Entity _entity)
		{
			return std::string(GetDisplayName(_scene, _entity).CStr()) + "###" + std::to_string(_entity.value);
		}
	}

	void SceneHierarchyPanel::OnGuiRender(Reverie::Context& _gui)
	{
		HandleDeleteKey(_gui);

		const Reverie::WindowScope window(_gui, "Scene Hierarchy", { .rect = { 20.0f, 80.0f, 300.0f, 380.0f }, .minSize = { 200.0f, 160.0f } });
		if (!window || scene == nullptr) return;

		(void)Reverie::InputText(_gui, "##Search", searchQuery, { .hint = "Search" });
		Reverie::Tooltip(_gui, "Search for entities by name.");
		DrawTree(_gui);
		DrawMenu(_gui);

		if (parentChange)
		{
			SetParent(*scene, parentChange->entity, parentChange->parent);
			parentChange.Reset();
		}
	}

	void SceneHierarchyPanel::DrawTree(Reverie::Context& _gui)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::WidgetId listId = _gui.GetId("Entities");
		const Reverie::ScrollScope list(_gui, "Entities", { .padding = Reverie::Padding::All(1.0f), .style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding } });

		// 빈 곳에서 받는 것은 줄보다 먼저 부른다. 그래야 줄 위에서는 줄이 대신 받는다
		if (_gui.ButtonBehavior(listId).clicked)
		{
			selectedEntity = Entity{};
		}
		if (_gui.IsRightClicked(listId))
		{
			OpenMenu(Entity{}, Reverie::InvalidWidgetId);
		}
		const auto hasParent = [this](const EntityDrag& _drag) { return !GetParent(*scene, _drag.entity).IsNull(); };
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, listId, hasParent))
		{
			parentChange = ParentChange{ dropped->entity, Entity{} };
		}

		if (!searchQuery.empty())
		{
			DrawSearchResult(_gui, scene->rootEntities);
		}
		else
		{
			for (const Entity entity : scene->rootEntities)
			{
				DrawEntity(_gui, entity);
			}
		}

		// 줄이 가득 차도 빈 곳을 누르거나 거기에 놓을 수 있게 남겨 둔다
		const Reverie::BoxScope space(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Fixed(24.0f) });
	}

	void SceneHierarchyPanel::DrawEntity(Reverie::Context& _gui, Entity _entity)
	{
		const Array<Entity>& children = scene->store.Find<HierarchyComponent>(_entity)->children;
		const bool isLeaf = children.IsEmpty() || !searchQuery.empty();

		const std::string label = GetLabel(*scene, _entity);
		const Reverie::TreeScope node(_gui, label, { .selected = _entity == selectedEntity, .leaf = isLeaf });
		Reverie::DragSource(_gui, EntityDrag{ _entity }, label);

		const auto canBeChild = [this, _entity](const EntityDrag& _drag)
			{
				return scene->store.IsAlive(_drag.entity) && GetParent(*scene, _drag.entity) != _entity && !IsInside(*scene, _entity, _drag.entity);
			};
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, canBeChild))
		{
			parentChange = ParentChange{ dropped->entity, _entity };
			_gui.SetExpanded(node.GetId(), true); // 접힌 줄에 놓아도 어디로 갔는지 보인다
		}

		if (node.IsClicked())
		{
			selectedEntity = _entity;
		}
		if (node.IsDoubleClicked() && !isLeaf)
		{
			_gui.SetExpanded(node.GetId(), !_gui.IsExpanded(node.GetId()));
		}
		if (_gui.IsRightClicked(node.GetId()))
		{
			selectedEntity = _entity;
			OpenMenu(_entity, node.GetId());
		}

		if (node)
		{
			for (const Entity child : children)
			{
				DrawEntity(_gui, child);
			}
		}
	}

	// 접힌 부모 안에 있어도 보이도록 찾은 것만 계층 없이 늘어놓는다
	void SceneHierarchyPanel::DrawSearchResult(Reverie::Context& _gui, const Array<Entity>& _entities)
	{
		for (const Entity entity : _entities)
		{
			if (GetDisplayName(*scene, entity).Contains(searchQuery.c_str()))
			{
				DrawEntity(_gui, entity);
			}
			DrawSearchResult(_gui, scene->store.Find<HierarchyComponent>(entity)->children);
		}
	}

	void SceneHierarchyPanel::OpenMenu(Entity _entity, Reverie::WidgetId _node)
	{
		shouldOpenMenu = true;
		menuEntity = _entity;
		menuNode = _node;
	}

	void SceneHierarchyPanel::DrawMenu(Reverie::Context& _gui)
	{
		if (shouldOpenMenu)
		{
			_gui.OpenPopup(_gui.GetId("Menu"));
			shouldOpenMenu = false;
		}

		const Reverie::PopupScope popup(_gui, "Menu", { .minWidth = 180.0f });
		if (!popup) return;

		if (menuEntity.IsNull())
		{
			if (Reverie::MenuItem(_gui, "Create Empty Entity"))
			{
				CreateSelected("Empty Entity");
			}
			if (Reverie::MenuItem(_gui, "Create Camera"))
			{
				scene->store.Set(CreateSelected("Camera"), CameraComponent{});
			}
			return;
		}

		if (Reverie::MenuItem(_gui, "Create Child Entity"))
		{
			SetParent(*scene, CreateSelected("Child Entity"), menuEntity);
			_gui.SetExpanded(menuNode, true);
		}
		Reverie::Separator(_gui);
		// TODO: 엔티티 복제 기능
		(void)Reverie::MenuItem(_gui, "Duplicate", { .enabled = false });
		if (Reverie::MenuItem(_gui, "Delete", { .shortcut = "Del" }))
		{
			entityToDelete = menuEntity;
		}
		Reverie::Separator(_gui);
		// TODO: 이름 변경 기능
		(void)Reverie::MenuItem(_gui, "Rename", { .shortcut = "F2", .enabled = false });
	}

	void SceneHierarchyPanel::HandleDeleteKey(const Reverie::Context& _gui)
	{
		if (_gui.WantsTextInput()) return;

		const auto& events = _gui.GetInput().keyboard;
		const bool isPressed = DreamSTL::AnyOf(events.data(), events.data() + events.size(), [](const Reverie::KeyboardEvent& _event)
			{
				const auto* key = std::get_if<Reverie::KeyEvent>(&_event);
				return key != nullptr && key->key == Reverie::Key::Delete;
			});
		if (isPressed)
		{
			entityToDelete = selectedEntity;
		}
	}

	void SceneHierarchyPanel::Update()
	{
		// 고른 엔티티나 그 조상이 지워지면 선택도 저절로 풀린다. GetSelectedEntity가 지워진 것을 걸러 낸다
		if (!entityToDelete.IsNull())
		{
			DestroyEntity(*scene, entityToDelete);
			entityToDelete = Entity{};
		}
	}

	Entity SceneHierarchyPanel::GetSelectedEntity() const
	{
		return scene != nullptr && scene->store.IsAlive(selectedEntity) ? selectedEntity : Entity{};
	}

	Entity SceneHierarchyPanel::CreateSelected(const String& _name)
	{
		selectedEntity = CreateEntity(*scene, _name);
		return selectedEntity;
	}
}
