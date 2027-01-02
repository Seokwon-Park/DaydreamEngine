#pragma once

#include "Daydream.h"
#include "UIPanel.h"
#include "../Workspace.h"


namespace Daydream
{
	class PropertyPanel : public UIPanel
	{
	public:
		// 둘 다 이 패널보다 오래 살아야 한다
		PropertyPanel(Workspace& _workspace, const AssetManager& _assetManager)
			: workspace(_workspace), assetManager(_assetManager) {}

		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		void DrawComponents(Reverie::Context& _gui);
		void DrawFields(Reverie::Context& _gui, const ComponentType& _type);
		bool HasAll(const ComponentType& _type) const;   // 선택한 엔티티가 모두 가졌다
		bool HasAny(const ComponentType& _type) const;
		const ComponentType* DrawGroup(Reverie::Context& _gui, const ComponentType& _type);        // 같은 묶음의 다른 것을 골랐으면 그것, 아니면 nullptr
		void DrawAddComponent(Reverie::Context& _gui);
		void DrawComponentMenu(Reverie::Context& _gui);

		// 바꿨으면 새 값. 바꾸지 않은 부분은 빼거나 null로 두어 엔티티마다 가진 값이 남는다. _field의 값은 그대로 둔다
		Optional<DataValue> DrawField(Reverie::Context& _gui, const Field& _field, const Array<bool>& _mixed);
		void RefreshAssets();

		Workspace& workspace;
		const AssetManager& assetManager;
		// 그리는 동안의 선택. 마지막이 기준이고 값은 기준의 것을 보여 준다. 명령이 선택을 바꿀 수 있어서 복사해 둔다
		Array<EntityId> selectedIds;
		Array<Entity> selectedEntities;
		UInt64 selectionKey = 0;   // 선택이 바뀌면 달라진다. 치던 글자가 다른 엔티티로 넘어가지 않게 위젯의 ID에 넣는다

		// 이름순. 매 프레임 모으면 느려서 목록을 열 수 있을 때만 다시 모은다
		Array<AssetMetadata> meshes;
		Array<AssetMetadata> materials;
		Array<AssetMetadata> textures;

		String componentQuery;
		const ComponentType* menuType = nullptr;   // 제목을 우클릭한 컴포넌트
		bool shouldOpenMenu = false;
	};
}
