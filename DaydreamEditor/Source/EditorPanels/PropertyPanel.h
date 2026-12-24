#pragma once

#include <string>
#include <string_view>

#include "Daydream.h"
#include "UIPanel.h"


namespace Daydream
{
	class PropertyPanel : public UIPanel
	{
	public:
		explicit PropertyPanel(const ComponentList& _components) : components(_components) {}   // 패널보다 오래 살아야 한다

		void OnGuiRender(Reverie::Context& _gui) override;

		void SetSelectedEntity(GameEntity* _selectedEntity) { selectedEntity = _selectedEntity; }
	private:
		void DrawName(Reverie::Context& _gui);
		void DrawComponents(Reverie::Context& _gui);
		bool DrawSection(Reverie::Context& _gui, std::string_view _name, const Array<Field>& _fields);   // 값을 바꿨으면 true
		void DrawAddComponent(Reverie::Context& _gui);

		bool DrawField(Reverie::Context& _gui, const Field& _field);   // 값을 바꿨으면 true
		void RefreshAssets();

		const ComponentList& components;
		GameEntity* selectedEntity = nullptr;

		// 이름순. 매 프레임 모으면 느려서 목록을 열 수 있을 때만 다시 모은다
		Array<AssetMetadata> meshes;
		Array<AssetMetadata> materials;
		Array<AssetMetadata> textures;

		std::string componentQuery;
	};
}
