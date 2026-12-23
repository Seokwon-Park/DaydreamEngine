#pragma once
#include "Daydream/Core/Layer.h"

namespace Reverie { class Context; }

namespace Daydream
{
	class WindowsGuiInput;

	// ReverieGUI의 한 프레임을 만들어 렌더 스레드로 보낸다. ImGui를 걷어 낼 때까지 ImGuiLayer 위에 함께 그린다.
	// 마우스와 키보드는 이 UI가 쓰는 것만 가져오고 나머지는 ImGui와 엔진으로 간다.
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

		// 마우스가 이 UI의 창 위에 있거나 여기서 누르고 있는지. true인 동안 ImGui는 마우스를 쓰지 않는다
		bool OwnsMouse() const;
	private:
		UniquePtr<Reverie::Context> context;
		UniquePtr<WindowsGuiInput> input; // context를 쓰므로 먼저 지워져야 한다
	};
}
