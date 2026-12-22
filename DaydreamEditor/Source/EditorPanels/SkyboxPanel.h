#pragma once

#include "Daydream.h"
#include "UIPanel.h"

namespace Daydream
{
	class SkyboxPanel : public UIPanel
	{
	public:
		SkyboxPanel();
		~SkyboxPanel();

		inline void SetSkybox(Skybox* _skybox) { skybox = _skybox; }

		void OnImGuiRender();
	private:
		const char* faceLabels[6] = { "Right (+X)", "Left (-X)", "Top (+Y)", "Bottom (-Y)", "Front (+Z)", "Back (-Z)" };

		Int32 mipLevel = 0;

		Skybox* skybox = nullptr;
	};
}