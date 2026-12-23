#include "SceneHierarchyPanel.h"

#include <algorithm>
#include <variant>

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		struct EntityDrag
		{
			EntityHandle entity;
		};

		// 이름은 겹칠 수 있고 바뀌기도 하므로 핸들을 ID로 쓴다
		std::string GetLabel(const GameEntity& _entity)
		{
			return std::string(_entity.GetName().CStr(), _entity.GetName().Size()) + "###" + std::to_string(_entity.GetHandle().GetID());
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
			if (GameEntity* entity = FindEntity(parentChange->entity))
			{
				entity->SetParent(parentChange->parent);
			}
			parentChange.reset();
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
			selectedEntity = EntityHandle();
		}
		if (_gui.IsRightClicked(listId))
		{
			OpenMenu(EntityHandle(), Reverie::InvalidWidgetId);
		}
		const auto hasParent = [this](const EntityDrag& _drag)
			{
				const GameEntity* entity = FindEntity(_drag.entity);
				return entity != nullptr && entity->HasParent();
			};
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, listId, hasParent))
		{
			parentChange = { dropped->entity, EntityHandle() };
		}

		if (!searchQuery.empty())
		{
			DrawSearchResult(_gui, scene->GetRootEntities());
		}
		else
		{
			for (const EntityHandle handle : scene->GetRootEntities())
			{
				if (GameEntity* entity = FindEntity(handle))
				{
					DrawEntity(_gui, *entity);
				}
			}
		}

		// 줄이 가득 차도 빈 곳을 누르거나 거기에 놓을 수 있게 남겨 둔다
		const Reverie::BoxScope space(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Fixed(24.0f) });
	}

	void SceneHierarchyPanel::DrawEntity(Reverie::Context& _gui, GameEntity& _entity)
	{
		const EntityHandle handle = _entity.GetHandle();
		const Array<EntityHandle>& children = _entity.GetChildrenHandles();
		const bool isLeaf = children.IsEmpty() || !searchQuery.empty();

		const std::string label = GetLabel(_entity);
		const Reverie::TreeScope node(_gui, label, { .selected = handle == selectedEntity, .leaf = isLeaf });
		Reverie::DragSource(_gui, EntityDrag{ handle }, label);

		const auto canBeChild = [this, handle](const EntityDrag& _drag)
			{
				const GameEntity* entity = FindEntity(_drag.entity);
				return entity != nullptr && entity->GetParentHandle() != handle && !IsInside(handle, _drag.entity);
			};
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, canBeChild))
		{
			parentChange = { dropped->entity, handle };
			_gui.SetExpanded(node.GetId(), true); // 접힌 줄에 놓아도 어디로 갔는지 보인다
		}

		if (node.IsClicked())
		{
			selectedEntity = handle;
		}
		if (node.IsDoubleClicked() && !isLeaf)
		{
			_gui.SetExpanded(node.GetId(), !_gui.IsExpanded(node.GetId()));
		}
		if (_gui.IsRightClicked(node.GetId()))
		{
			selectedEntity = handle;
			OpenMenu(handle, node.GetId());
		}

		if (node)
		{
			for (const EntityHandle childHandle : children)
			{
				if (GameEntity* child = FindEntity(childHandle))
				{
					DrawEntity(_gui, *child);
				}
			}
		}
	}

	// 접힌 부모 안에 있어도 보이도록 찾은 것만 계층 없이 늘어놓는다
	void SceneHierarchyPanel::DrawSearchResult(Reverie::Context& _gui, const Array<EntityHandle>& _entities)
	{
		for (const EntityHandle handle : _entities)
		{
			GameEntity* entity = FindEntity(handle);
			if (entity == nullptr) continue;

			if (entity->GetName().Contains(searchQuery.c_str()))
			{
				DrawEntity(_gui, *entity);
			}
			DrawSearchResult(_gui, entity->GetChildrenHandles());
		}
	}

	void SceneHierarchyPanel::OpenMenu(EntityHandle _entity, Reverie::WidgetId _node)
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

		if (!menuEntity.IsValid())
		{
			if (Reverie::MenuItem(_gui, "Create Empty Entity"))
			{
				CreateEntity("Empty Entity");
			}
			if (Reverie::MenuItem(_gui, "Create Camera"))
			{
				CreateEntity("Camera")->AddComponent<CameraComponent>();
			}
			return;
		}

		if (Reverie::MenuItem(_gui, "Create Child Entity"))
		{
			CreateEntity("Child Entity")->SetParent(menuEntity);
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
		// 다른 패널을 옮길 때까지는 ImGui에서 글자를 고치는 중인지도 봐야 한다
		if (_gui.WantsTextInput() || ImGui::GetIO().WantTextInput) return;

		const bool isPressed = std::ranges::any_of(_gui.GetInput().keyboard, [](const Reverie::KeyboardEvent& _event)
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
		// 고른 엔티티나 그 조상이 지워지면 선택도 저절로 풀린다. FindEntity가 지워진 핸들을 걸러 낸다
		if (entityToDelete.IsValid())
		{
			scene->DestroyEntity(entityToDelete);
			entityToDelete = EntityHandle();
		}
	}

	GameEntity* SceneHierarchyPanel::CreateEntity(const String& _name)
	{
		selectedEntity = scene->CreateGameEntity(_name);
		return scene->GetEntity(selectedEntity);
	}

	GameEntity* SceneHierarchyPanel::FindEntity(EntityHandle _handle) const
	{
		return scene != nullptr && scene->IsHandleValid(_handle) ? scene->GetEntity(_handle) : nullptr;
	}

	bool SceneHierarchyPanel::IsInside(EntityHandle _entity, EntityHandle _ancestor) const
	{
		for (const GameEntity* entity = FindEntity(_entity); entity != nullptr; entity = FindEntity(entity->GetParentHandle()))
		{
			if (entity->GetHandle() == _ancestor) return true;
		}
		return false;
	}
}
