#pragma once

#include <string>

#include "Daydream.h"
#include "UIPanel.h"
#include "../CommandMenu.h"
#include "../Workspace.h"

#include "ReverieGUI/WidgetId.h"


namespace Daydream
{
	class SceneHierarchyPanel : public UIPanel
	{
	public:
		// 둘 다 이 패널보다 오래 살아야 한다
		SceneHierarchyPanel(Workspace& _workspace, CommandMenu& _commandMenu) : workspace(_workspace), commandMenu(_commandMenu) {}

		void OnGuiRender(Reverie::Context& _gui) override;
		void ShowSelection() { isShowRequested = true; }       // 선택한 엔티티의 줄이 보이게 부모를 펼치고 스크롤한다
		void StartRenaming() { isRenameRequested = true; }   // 선택한 엔티티의 줄에 이름을 치는 칸을 띄운다
	private:
		struct ParentChange
		{
			Array<EntityId> entities;
			EntityId parent;   // 비어 있으면 루트로 옮긴다
		};

		// 펼쳐져서 목록에 나오는 엔티티 하나
		struct Row
		{
			Entity entity;
			int depth;
			int parent;   // 부모가 있는 줄. 없으면 -1
			bool isLeaf;
		};

		void CollectRows(const Reverie::Context& _gui, const Array<Entity>& _entities, int _depth, int _parent);
		void CollectSearchResult(const Array<Entity>& _entities);
		void AddRow(const Row& _row);
		void DrawTree(Reverie::Context& _gui);
		bool DrawRow(Reverie::Context& _gui, const Row& _row);   // 줄을 골랐으면 true
		void SelectRow(const Reverie::Context& _gui, int _row);   // 함께 누른 Ctrl과 Shift에 따라 선택을 바꾼다
		Array<EntityId> GetDragged(EntityId _entity) const;       // 고른 줄을 끌면 고른 것 전부, 아니면 그 줄만
		bool CanMove(EntityId _dragged, Entity _parent) const;
		void DrawMenu(Reverie::Context& _gui);
		void OpenMenu(EntityId _entity, Reverie::WidgetId _node);
		void ExpandParents(Reverie::Context& _gui);
		void OpenRename(Reverie::Context& _gui);
		void DrawRename(Reverie::Context& _gui);

		Workspace& workspace;
		CommandMenu& commandMenu;
		Optional<ParentChange> parentChange;   // 트리를 그리는 동안에는 계층을 바꿀 수 없어서 모아 둔다

		bool shouldOpenMenu = false;
		EntityId menuEntity;   // 우클릭한 엔티티. 비어 있으면 빈 곳을 눌렀다
		Reverie::WidgetId menuNode = Reverie::InvalidWidgetId;   // 그 엔티티의 줄

		bool isShowRequested = false;

		bool isRenameRequested = false;
		EntityId renamedEntity;
		float renameWidth = 0.0f;
		bool shouldFocusRename = false;

		std::string searchQuery;
		Array<Row> rows;        // 매 프레임 다시 모은다. 위젯은 이 가운데 보이는 것만 만든다
		int selectedRow = -1;   // 선택의 기준인 엔티티. 접힌 부모 안에 있으면 -1
		Reverie::WidgetId selectedNode = Reverie::InvalidWidgetId;   // 그 줄. selectedRow가 -1이면 예전 것이다
		Reverie::WidgetId listNode = Reverie::InvalidWidgetId;
	};
}
