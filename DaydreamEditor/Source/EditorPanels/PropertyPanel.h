#pragma once

#include <string>

#include "Daydream.h"
#include "UIPanel.h"


namespace Daydream
{
	class PropertyPanel : public UIPanel
	{
	public:
		void OnGuiRender(Reverie::Context& _gui) override;

		void SetSelectedEntity(GameEntity* _selectedEntity) { selectedEntity = _selectedEntity; }
	private:
		void DrawName(Reverie::Context& _gui);
		void DrawComponents(Reverie::Context& _gui);
		void DrawAddComponent(Reverie::Context& _gui);

		bool DrawField(Reverie::Context& _gui, const Field& _field);   // 값을 바꿨으면 true
		void RefreshAssets();

		GameEntity* selectedEntity = nullptr;

		// 이름순. 매 프레임 모으면 느려서 목록을 열 수 있을 때만 다시 모은다
		Array<AssetMetadata> meshes;
		Array<AssetMetadata> materials;
		Array<AssetMetadata> textures;

		std::string componentQuery;
	};
}
