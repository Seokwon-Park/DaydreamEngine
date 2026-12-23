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
		void SetSelectedEntity(GameEntity* _entity) { selectedEntity = _entity ? _entity->GetHandle() : EntityHandle(); }
		GameEntity* GetSelectedEntity() const { return FindEntity(selectedEntity); }

		void Update();
		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		struct ParentChange
		{
			EntityHandle entity;
			EntityHandle parent;   // 유효하지 않으면 루트로 옮긴다
		};

		void DrawTree(Reverie::Context& _gui);
		void DrawEntity(Reverie::Context& _gui, GameEntity& _entity);
		void DrawSearchResult(Reverie::Context& _gui, const Array<EntityHandle>& _entities);
		void DrawMenu(Reverie::Context& _gui);
		void HandleDeleteKey(const Reverie::Context& _gui);
		void OpenMenu(EntityHandle _entity, Reverie::WidgetId _node);

		GameEntity* CreateEntity(const String& _name);
		GameEntity* FindEntity(EntityHandle _handle) const;   // 지워진 엔티티면 nullptr
		bool IsInside(EntityHandle _entity, EntityHandle _ancestor) const;

		Scene* scene = nullptr;   // 소유하지 않음. 주인은 EditorLayer
		EntityHandle selectedEntity;
		EntityHandle entityToDelete;
		std::optional<ParentChange> parentChange;   // 트리를 그리는 동안에는 계층을 바꿀 수 없어서 모아 둔다

		bool shouldOpenMenu = false;
		EntityHandle menuEntity;   // 우클릭한 엔티티. 유효하지 않으면 빈 곳을 눌렀다
		Reverie::WidgetId menuNode = Reverie::InvalidWidgetId;   // 그 엔티티의 줄

		std::string searchQuery;
	};
}
