#pragma once

#include "ImGuiRenderer.h"

#include "Daydream/Core/Layer.h"

#include "Daydream/Event/KeyEvent.h"
#include "Daydream/Event/MouseEvent.h"
#include "Daydream/Event/ApplicationEvent.h"


namespace Daydream
{
	class ImGuiLayer : public Layer
	{
	public:
		ImGuiLayer();
		~ImGuiLayer();

		static void Init();
		static void Shutdown();

		void OnAttach() override;
		void OnDetach() override;
		void OnEvent(Event& _event) override;
		
		void BeginImGui();
		void EndImGui();
		void UpdateImGuiWindows();

		void BlockEvents(bool _isBlockEvents) { isBlockEvents = _isBlockEvents; }
	protected:

	private:
		void SetDarkThemeColors();
		
		// 렌더 스레드가 처리해야 할 폰트 텍스처 변경이 이번 프레임에 있는지
		bool hasPendingTextures = false;
		bool isBlockEvents = true;
	};
}
