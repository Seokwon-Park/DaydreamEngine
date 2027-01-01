#include "SceneHierarchyPanel.h"

#include <algorithm>

#include "NameField.h"
#include "../Commands.h"
#include "../InputText.h"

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
		String GetIdLabel(EntityId _entity)
		{
			return "###" + ToString(_entity.value);
		}

		String GetLabel(const Scene& _scene, Entity _entity)
		{
			return GetDisplayName(_scene, _entity) + GetIdLabel(GetId(_scene, _entity));
		}
	}

	void SceneHierarchyPanel::OnGuiRender(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Scene Hierarchy", { .rect = { 20.0f, 80.0f, 300.0f, 380.0f }, .minSize = { 200.0f, 160.0f } });
		if (!window)
		{
			isShowRequested = false;
			isRenameRequested = false;
			return;
		}

		(void)InputText(_gui, "##Search", searchQuery, { .hint = "Search" });
		Reverie::Tooltip(_gui, "Search for entities by name.");
		DrawTree(_gui);
		OpenRename(_gui);
		DrawRename(_gui);
		DrawMenu(_gui);

		if (parentChange)
		{
			String error;
			if (!SetParent(workspace, parentChange->entity, parentChange->parent, error)) DAYDREAM_ERROR("Could not change the parent: {}", error);
			parentChange.Reset();
		}
	}

	void SceneHierarchyPanel::DrawTree(Reverie::Context& _gui)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::WidgetId listId = _gui.GetId("Entities");
		listNode = listId;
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
		const Scene& scene = workspace.GetShownScene();
		const auto hasParent = [this, &scene](const EntityDrag& _drag) { return !workspace.IsPlaying() && !GetParent(scene, FindEntity(scene, _drag.entity)).IsNull(); };
		if (const auto dropped = Reverie::DropTarget<EntityDrag>(_gui, listId, hasParent))
		{
			parentChange = ParentChange{ dropped->entity, {} };
		}

		if (isShowRequested || isRenameRequested) ExpandParents(_gui);
		rows.Clear();
		selectedRow = -1;
		if (searchQuery.IsEmpty())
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
		if (isShowRequested && selectedRow >= 0) _gui.SetFocus(selectedNode);   // 줄을 클릭한 것과 같아지고, 가려져 있으면 다음 프레임에 스크롤된다
		isShowRequested = false;

		// 줄이 가득 차도 빈 곳을 누르거나 거기에 놓을 수 있게 남겨 둔다
		const Reverie::BoxScope space(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Fixed(24.0f) });
	}

	void SceneHierarchyPanel::CollectRows(const Reverie::Context& _gui, const Array<Entity>& _entities, int _depth, int _parent)
	{
		for (const Entity entity : _entities)
		{
			const Array<Entity>& children = workspace.GetShownScene().store.Find<HierarchyComponent>(entity)->children;
			const int row = static_cast<int>(rows.Size());
			AddRow({ entity, _depth, _parent, children.IsEmpty() });
			if (!children.IsEmpty() && _gui.IsExpanded(_gui.GetId(ToStdView(GetIdLabel(GetId(workspace.GetShownScene(), entity))))))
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
			if (GetDisplayName(workspace.GetShownScene(), entity).Contains(searchQuery))
			{
				AddRow({ entity, 0, -1, true });
			}
			CollectSearchResult(workspace.GetShownScene().store.Find<HierarchyComponent>(entity)->children);
		}
	}

	void SceneHierarchyPanel::AddRow(const Row& _row)
	{
		if (GetId(workspace.GetShownScene(), _row.entity) == workspace.GetSelection())
		{
			selectedRow = static_cast<int>(rows.Size());
		}
		rows.Add(_row);
	}

	void SceneHierarchyPanel::DrawRow(Reverie::Context& _gui, const Row& _row)
	{
		const Scene& scene = workspace.GetShownScene();
		const Entity entity = _row.entity;
		const EntityId id = GetId(scene, entity);
		const String label = GetLabel(scene, entity);
		const Reverie::TreeScope node(_gui, ToStdView(label), { .selected = id == workspace.GetSelection(), .leaf = _row.isLeaf, .depth = _row.depth, .parentRow = _row.parent });
		if (id == workspace.GetSelection()) selectedNode = node.GetId();
		Reverie::DragSource(_gui, EntityDrag{ id }, ToStdView(label));

		const auto canBeChild = [this, &scene, entity](const EntityDrag& _drag)
			{
				const Entity dragged = FindEntity(scene, _drag.entity);
				return !workspace.IsPlaying() && !dragged.IsNull() && GetParent(scene, dragged) != entity && !IsInside(scene, entity, dragged);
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

	void SceneHierarchyPanel::ExpandParents(Reverie::Context& _gui)
	{
		const Scene& scene = workspace.GetShownScene();
		for (Entity parent = GetParent(scene, FindEntity(scene, workspace.GetSelection())); !parent.IsNull(); parent = GetParent(scene, parent))
		{
			_gui.SetExpanded(_gui.GetId(ToStdView(GetIdLabel(GetId(scene, parent)))), true);
		}
	}

	void SceneHierarchyPanel::OpenRename(Reverie::Context& _gui)
	{
		if (!isRenameRequested) return;
		renamedEntity = workspace.GetSelection();
		if (renamedEntity.IsNull())
		{
			isRenameRequested = false;
			return;
		}
		if (selectedRow < 0)
		{
			searchQuery.Clear();   // 찾은 것 가운데 없다. 다음 프레임에 줄이 생긴다
			return;
		}

		const std::optional<Reverie::LayoutRect> row = _gui.GetLayoutRect(selectedNode);
		const std::optional<Reverie::LayoutRect> list = _gui.GetLayoutRect(listNode);
		if (!row || !list) return;   // 방금 펼쳐서 아직 자리가 없다
		isRenameRequested = false;

		// 글자가 줄의 글자 위에 겹치게 놓는다. 줄이 가려져 있으면 목록의 끝에 놓는다
		const Reverie::Theme& theme = _gui.GetTheme();
		const float x = row->rect.x + theme.indent * static_cast<float>(rows[selectedRow].depth + 1) - theme.paddingX * 0.5f - theme.borderThickness;
		const float y = std::clamp(row->rect.y, list->rect.y, std::max(list->rect.y, list->rect.Bottom() - row->rect.h));
		renameWidth = std::max(120.0f, row->rect.Right() - x);
		_gui.OpenPopup(_gui.GetId("Rename"), { x, y - 4.0f, 0.0f, 0.0f });
		shouldFocusRename = true;
	}

	void SceneHierarchyPanel::DrawRename(Reverie::Context& _gui)
	{
		const Reverie::PopupScope popup(_gui, "Rename", { .minWidth = renameWidth, .padding = Reverie::Padding::All(0.0f) });
		if (!popup) return;

		const Reverie::WidgetId field = _gui.GetId("##Name");
		if (shouldFocusRename)
		{
			_gui.SetFocus(field);
			shouldFocusRename = false;
		}
		(void)DrawNameField(_gui, "##Name", workspace, renamedEntity);
		if (_gui.IsEditing(field)) return;

		// Enter나 Esc를 눌렀다. 방향키가 이 줄부터 이어지게 한다
		_gui.CloseAllPopups();
		_gui.SetFocus(selectedNode);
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
			DataValue arguments;
			arguments.Set("name", "Empty Entity");
			commandMenu.DrawItem(_gui, "CreateEntity", "Create Empty Entity", arguments);
			commandMenu.DrawItem(_gui, "CreateCamera");
			return;
		}

		DataValue arguments;
		arguments.Set("name", "Child Entity");
		arguments.Set("parent", menuEntity.ToString());
		if (commandMenu.DrawItem(_gui, "CreateEntity", "Create Child Entity", arguments)) _gui.SetExpanded(menuNode, true);
		Reverie::Separator(_gui);
		// 우클릭하면 그 엔티티가 선택된다. 셋 다 선택한 것에 한다
		commandMenu.DrawItem(_gui, "StartRenaming");
		commandMenu.DrawItem(_gui, "DuplicateEntity");
		commandMenu.DrawItem(_gui, "DeleteEntity");
	}
}
