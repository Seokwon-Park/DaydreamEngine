#pragma once

#include <string>

#include "Daydream.h"
#include "UIPanel.h"

#include "ReverieGUI/WidgetId.h"


namespace Daydream
{
	class SceneHierarchyPanel : public UIPanel
	{
	public:
		void SetCurrentContext(Scene* _scene);   // 씬의 내용을 통째로 바꾼 뒤에도 부른다. 고른 것과 하려던 일을 잊는다
		void SetSelectedEntity(Entity _entity) { selectedEntity = _entity; }
		Entity GetSelectedEntity() const;   // 지워졌으면 비어 있다

		void Update();
		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		struct ParentChange
		{
			Entity entity;
			Entity parent;   // 비어 있으면 루트로 옮긴다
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
		void DrawRow(Reverie::Context& _gui, const Row& _row);
		void DrawMenu(Reverie::Context& _gui);
		void OpenMenu(Entity _entity, Reverie::WidgetId _node);

		Entity CreateSelected(const String& _name);   // 만들고 고른다

		Scene* scene = nullptr;   // 소유하지 않음. 주인은 Editor
		Entity selectedEntity;
		Entity entityToDelete;
		Optional<ParentChange> parentChange;   // 트리를 그리는 동안에는 계층을 바꿀 수 없어서 모아 둔다

		bool shouldOpenMenu = false;
		Entity menuEntity;   // 우클릭한 엔티티. 비어 있으면 빈 곳을 눌렀다
		Reverie::WidgetId menuNode = Reverie::InvalidWidgetId;   // 그 엔티티의 줄

		std::string searchQuery;
		Array<Row> rows;        // 매 프레임 다시 모은다. 위젯은 이 가운데 보이는 것만 만든다
		int selectedRow = -1;   // 고른 엔티티가 접힌 부모 안에 있으면 -1
	};
}
