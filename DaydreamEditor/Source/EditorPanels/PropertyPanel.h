#pragma once

#include <string>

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
		const ComponentType* DrawGroup(Reverie::Context& _gui, const ComponentType& _type);        // 같은 묶음의 다른 것을 골랐으면 그것, 아니면 nullptr
		void DrawAddComponent(Reverie::Context& _gui);
		void DrawComponentMenu(Reverie::Context& _gui);

		Optional<DataValue> DrawField(Reverie::Context& _gui, const Field& _field);   // 바꿨으면 새 값. _field의 값은 그대로 둔다
		void RefreshAssets();

		Workspace& workspace;
		const AssetManager& assetManager;
		EntityId selectedId;       // 그리는 동안의 선택
		Entity selectedEntity;

		// 이름순. 매 프레임 모으면 느려서 목록을 열 수 있을 때만 다시 모은다
		Array<AssetMetadata> meshes;
		Array<AssetMetadata> materials;
		Array<AssetMetadata> textures;

		std::string componentQuery;
		const ComponentType* menuType = nullptr;   // 제목을 우클릭한 컴포넌트
		bool shouldOpenMenu = false;
	};
}
