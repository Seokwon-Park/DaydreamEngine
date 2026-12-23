#pragma once
#include "Daydream/Core/Layer.h"

namespace Reverie { class Context; }

namespace Daydream
{
	// ReverieGUI의 한 프레임을 만들어 렌더 스레드로 보낸다. ImGui를 걷어 낼 때까지 ImGuiLayer 위에 함께 그린다.
	// 입력은 아직 받지 않는다.
	class GuiLayer : public Layer
	{
	public:
		GuiLayer();
		~GuiLayer() override;

		void OnAttach() override;

		// 이 API로 그릴 수 있는지. false면 BeginGui와 EndGui를 부르지 않는다
		bool IsAvailable() const { return context != nullptr; }

		// BeginGui와 EndGui 사이에서 모든 레이어의 OnGuiRender를 부른다
		Reverie::Context& BeginGui(Float32 _deltaTime);
		void EndGui();
	private:
		UniquePtr<Reverie::Context> context;
	};
}
