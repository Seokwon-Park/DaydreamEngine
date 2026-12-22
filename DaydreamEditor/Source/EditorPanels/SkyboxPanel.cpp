#include "SkyboxPanel.h"

namespace Daydream
{
	SkyboxPanel::SkyboxPanel()
	{
	}

	SkyboxPanel::~SkyboxPanel()
	{
		skybox = nullptr;
	}

	void SkyboxPanel::OnImGuiRender()
	{
		if (skybox == nullptr) return;

		ImGui::Begin("SkyboxSettings");

		ImGui::Text("Drop a panorama texture here");
		ImGui::Image(skybox->GetEnvironment()->GetDefaultSRV()->GetUIHandle(), ImVec2{ 400,200 });
		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(AssetManager::AssetTypeToString(AssetType::Texture2D).c_str()))
			{
				AssetHandle handle = *(const AssetHandle*)payload->Data;
				skybox->SetEnvironment(AssetManager::GetAsset<Texture2D>(handle));
			}
			ImGui::EndDragDropTarget();
		}

		// Each row: sky, diffuse light, specular light
		ImGui::SliderInt("Mip", &mipLevel, 0, skybox->GetPrefilterMipLevels() - 1);
		for (int i = 0; i < 6; i++)
		{
			ImGui::Text(faceLabels[i]);
			ImGui::Image(skybox->GetSkyboxFaceSRV(i)->GetUIHandle(), ImVec2{ 100,100 });
			ImGui::SameLine();
			ImGui::Image(skybox->GetIrradianceFaceSRV(i)->GetUIHandle(), ImVec2{ 100,100 });
			ImGui::SameLine();
			ImGui::Image(skybox->GetPrefilterFaceSRV(i, mipLevel)->GetUIHandle(), ImVec2{ 100,100 });
		}

		ImGui::Text("BRDF");
		ImGui::Image(skybox->GetBRDFSRV()->GetUIHandle(), ImVec2{ 100,100 });
		ImGui::End();
	}
}
