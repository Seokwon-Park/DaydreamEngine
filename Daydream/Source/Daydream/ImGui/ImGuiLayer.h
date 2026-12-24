#pragma once

#include "ImGuiRenderer.h"

#include "Daydream/Core/Layer.h"

#include "Daydream/Event/KeyEvent.h"
#include "Daydream/Event/MouseEvent.h"
#include "Daydream/Event/ApplicationEvent.h"


namespace Daydream
{
	class DaydreamWindow;

	class ImGuiLayer : public Layer
	{
	public:
		explicit ImGuiLayer(DaydreamWindow& _window);
		~ImGuiLayer();

		static void Init();
		static void Shutdown();

		void OnAttach() override;
		void OnDetach() override;
		void OnEvent(Event& _event) override;
		
		void BeginImGui();
		void EndImGui();
		// EndImGui에서 만든 그림을 그린다. 렌더 타겟을 연 뒤에 부른다
		void RenderImGui();
		void UpdateImGuiWindows();

		// ReverieGUI가 마우스를 쓰는 동안 끈다. 끄면 커서 모양도 바꾸지 않는다. BeginImGui 전에 부른다
		void SetMouseEnabled(bool _enabled);
		// 다음 프레임에 선택된 창과 편집하던 칸을 놓는다
		void ReleaseFocus() { shouldReleaseFocus = true; }
		bool WantsTextInput() const;

		void BlockEvents(bool _isBlockEvents) { isBlockEvents = _isBlockEvents; }
	protected:

	private:
		void SetDarkThemeColors();
		
		DaydreamWindow& window;
		ImDrawData* clonedDrawData = nullptr; // EndImGui와 RenderImGui 사이에만 있다
		// 렌더 스레드가 처리해야 할 폰트 텍스처 변경이 이번 프레임에 있는지
		bool hasPendingTextures = false;
		bool isBlockEvents = true;
		bool shouldReleaseFocus = false;
	};
}
