#include "SceneHierarchyPanel.h"

#include "../Commands.h"
#include "../SceneEdit.h"

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		struct EntityDrag
		{
			EntityId entity;
		};

		// 이름은 겹칠 수 있고 바뀌기도 한다. 지운 것을 되돌려도 펼친 채로 있도록 EntityId로 구분한다
		std::string GetIdLabel(EntityId _entity)
		{
			return "###" + std::to_string(_entity.value);
		}

		std::string GetLabel(const Scene& _scene, Entity _entity)
		{
			return GetDisplayName(_scene, _entity).CStr() + GetIdLabel(GetId(_scene, _entity));
		}
	}

	void SceneHierarchyPanel::OnGuiRender(Reverie::Context& _gui)
	{
		String error;
		if (_gui.TakeShortcut("Del") && !workspace.GetSelection().IsNull())
		{
			if (!DeleteEntity(workspace, workspace.GetSelection(), error)) DAYDREAM_ERROR("Could not delete: {}", error);
		}

		const Reverie::WindowScope window(_gui, "Scene Hierarchy", { .rect = { 20.0f, 80.0f, 300.0f, 380.0f }, .minSize = { 200.0f, 160.0f } });
		if (!window) return;

		(void)Reverie::InputText(_gui, "##Search", searchQuery, { .hint = "Search" });
		Reverie::Tooltip(_gui, "Search for entities by name.");
		DrawTree(_gui);
		DrawMenu(_gui);

		if (parentChange)
		{
			if (!SetParent(workspace, parentChange->entity, parentChange->parent, error)) DAYDREAM_ERROR("Could not change the parent: {}", error);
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
			workspace.Select({});
		}
		if (_gui.IsRightClicked(listId))
		{
			OpenMenu({}, Reverie::InvalidWidgetId);
		}
		const Scene& scene = workspace.GetScene();
		const auto hasParent = [&scene](const EntityDrag& _drag) { return !GetParent(scene, FindEntity(scene, _drag.entity)).IsNull(); };
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, listId, hasParent))
		{
			parentChange = ParentChange{ dropped->entity, {} };
		}

		rows.Clear();
		selectedRow = -1;
		if (searchQuery.empty())
		{
			CollectRows(_gui, scene.rootEntities, 0, -1);
		}
		else
		{
			CollectSearchResult(scene.rootEntities);
		}
		for (const int i : Reverie::ListRows(_gui, static_cast<int>(rows.Size()), { .selected = selectedRow }))
		{
			DrawRow(_gui, rows[i]);
		}

		// 줄이 가득 차도 빈 곳을 누르거나 거기에 놓을 수 있게 남겨 둔다
		const Reverie::BoxScope space(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Fixed(24.0f) });
	}

	void SceneHierarchyPanel::CollectRows(const Reverie::Context& _gui, const Array<Entity>& _entities, int _depth, int _parent)
	{
		for (const Entity entity : _entities)
		{
			const Array<Entity>& children = workspace.GetScene().store.Find<HierarchyComponent>(entity)->children;
			const int row = static_cast<int>(rows.Size());
			AddRow({ entity, _depth, _parent, children.IsEmpty() });
			if (!children.IsEmpty() && _gui.IsExpanded(_gui.GetId(GetIdLabel(GetId(workspace.GetScene(), entity)))))
			{
				CollectRows(_gui, children, _depth + 1, row);
			}
		}
	}

	// 접힌 부모 안에 있어도 보이도록 찾은 것만 계층 없이 늘어놓는다
	void SceneHierarchyPanel::CollectSearchResult(const Array<Entity>& _entities)
	{
		for (const Entity entity : _entities)
		{
			if (GetDisplayName(workspace.GetScene(), entity).Contains(searchQuery.c_str()))
			{
				AddRow({ entity, 0, -1, true });
			}
			CollectSearchResult(workspace.GetScene().store.Find<HierarchyComponent>(entity)->children);
		}
	}

	void SceneHierarchyPanel::AddRow(const Row& _row)
	{
		if (GetId(workspace.GetScene(), _row.entity) == workspace.GetSelection())
		{
			selectedRow = static_cast<int>(rows.Size());
		}
		rows.Add(_row);
	}

	void SceneHierarchyPanel::DrawRow(Reverie::Context& _gui, const Row& _row)
	{
		const Scene& scene = workspace.GetScene();
		const Entity entity = _row.entity;
		const EntityId id = GetId(scene, entity);
		const std::string label = GetLabel(scene, entity);
		const Reverie::TreeScope node(_gui, label, { .selected = id == workspace.GetSelection(), .leaf = _row.isLeaf, .depth = _row.depth, .parentRow = _row.parent });
		Reverie::DragSource(_gui, EntityDrag{ id }, label);

		const auto canBeChild = [&scene, entity](const EntityDrag& _drag)
			{
				const Entity dragged = FindEntity(scene, _drag.entity);
				return !dragged.IsNull() && GetParent(scene, dragged) != entity && !IsInside(scene, entity, dragged);
			};
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, canBeChild))
		{
			parentChange = ParentChange{ dropped->entity, id };
			_gui.SetExpanded(node.GetId(), true); // 접힌 줄에 놓아도 어디로 갔는지 보인다
		}

		if (node.IsClicked())
		{
			workspace.Select(id);
		}
		if (node.IsDoubleClicked() && !_row.isLeaf)
		{
			_gui.SetExpanded(node.GetId(), !_gui.IsExpanded(node.GetId()));
		}
		if (_gui.IsRightClicked(node.GetId()))
		{
			workspace.Select(id);
			OpenMenu(id, node.GetId());
		}
	}

	void SceneHierarchyPanel::OpenMenu(EntityId _entity, Reverie::WidgetId _node)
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

		String error;
		if (menuEntity.IsNull())
		{
			if (Reverie::MenuItem(_gui, "Create Empty Entity"))
			{
				CreateEntity(workspace, "Empty Entity", {}, error);
			}
			if (Reverie::MenuItem(_gui, "Create Camera"))
			{
				SceneEdit edit(workspace, "Create Camera");
				const EntityId camera = CreateEntity(workspace, "Camera", {}, error);
				if (AddComponent(workspace, camera, "Camera", error)) edit.Finish();
				else DAYDREAM_ERROR("Could not create a camera: {}", error);
			}
			return;
		}

		if (Reverie::MenuItem(_gui, "Create Child Entity"))
		{
			if (CreateEntity(workspace, "Child Entity", menuEntity, error).IsNull()) DAYDREAM_ERROR("Could not create an entity: {}", error);
			_gui.SetExpanded(menuNode, true);
		}
		Reverie::Separator(_gui);
		// TODO: 엔티티 복제 기능
		(void)Reverie::MenuItem(_gui, "Duplicate", { .enabled = false });
		if (Reverie::MenuItem(_gui, "Delete", { .shortcut = "Del" }))
		{
			if (!DeleteEntity(workspace, menuEntity, error)) DAYDREAM_ERROR("Could not delete: {}", error);
		}
		Reverie::Separator(_gui);
		// TODO: 이름 변경 기능
		(void)Reverie::MenuItem(_gui, "Rename", { .shortcut = "F2", .enabled = false });
	}
}
