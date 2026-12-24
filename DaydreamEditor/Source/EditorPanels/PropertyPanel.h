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
		// 셋 다 이 패널보다 오래 살아야 한다
		PropertyPanel(Scene* _scene, const ComponentList& _components, const AssetManager& _assetManager)
			: scene(_scene), components(_components), assetManager(_assetManager) {}

		void OnGuiRender(Reverie::Context& _gui) override;

		void SetSelectedEntity(Entity _entity) { selectedEntity = _entity; }   // 살아 있거나 비어 있어야 한다
	private:
		void DrawName(Reverie::Context& _gui);
		void DrawComponents(Reverie::Context& _gui);
		void DrawFields(Reverie::Context& _gui, const Array<Field>& _fields);
		const ComponentType* DrawGroup(Reverie::Context& _gui, const ComponentType& _type);        // 같은 묶음의 다른 것을 골랐으면 그것, 아니면 nullptr
		bool CanAdd(const ComponentType& _type) const;
		void DrawAddComponent(Reverie::Context& _gui);

		bool DrawField(Reverie::Context& _gui, const Field& _field);   // 값을 바꿨으면 true
		void RefreshAssets();

		Scene* scene = nullptr;
		const ComponentList& components;
		const AssetManager& assetManager;
		Entity selectedEntity;

		// 이름순. 매 프레임 모으면 느려서 목록을 열 수 있을 때만 다시 모은다
		Array<AssetMetadata> meshes;
		Array<AssetMetadata> materials;
		Array<AssetMetadata> textures;

		std::string componentQuery;
	};
}
