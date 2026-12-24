#pragma once

#include <optional>
#include <string>

#include "Daydream.h"
#include "UIPanel.h"

#include "ReverieGUI/WidgetId.h"


namespace Daydream
{
	class SceneHierarchyPanel : public UIPanel
	{
	public:
		void SetCurrentContext(Scene* _scene) { scene = _scene; }
		void SetSelectedEntity(GameEntity* _entity) { selectedEntity = _entity ? _entity->GetHandle() : Entity{}; }
		GameEntity* GetSelectedEntity() const { return FindEntity(selectedEntity); }

		void Update();
		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		struct ParentChange
		{
			Entity entity;
			Entity parent;   // 비어 있으면 루트로 옮긴다
		};

		void DrawTree(Reverie::Context& _gui);
		void DrawEntity(Reverie::Context& _gui, GameEntity& _entity);
		void DrawSearchResult(Reverie::Context& _gui, const Array<Entity>& _entities);
		void DrawMenu(Reverie::Context& _gui);
		void HandleDeleteKey(const Reverie::Context& _gui);
		void OpenMenu(Entity _entity, Reverie::WidgetId _node);

		GameEntity* CreateEntity(const String& _name);
		GameEntity* FindEntity(Entity _handle) const;   // 지워진 엔티티면 nullptr
		bool IsInside(Entity _entity, Entity _ancestor) const;

		Scene* scene = nullptr;   // 소유하지 않음. 주인은 Editor
		Entity selectedEntity;
		Entity entityToDelete;
		std::optional<ParentChange> parentChange;   // 트리를 그리는 동안에는 계층을 바꿀 수 없어서 모아 둔다

		bool shouldOpenMenu = false;
		Entity menuEntity;   // 우클릭한 엔티티. 비어 있으면 빈 곳을 눌렀다
		Reverie::WidgetId menuNode = Reverie::InvalidWidgetId;   // 그 엔티티의 줄

		std::string searchQuery;
	};
}
