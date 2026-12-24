#pragma once
#include "Daydream/Core/Layer.h"

namespace Reverie { class Context; class DrawDataSnapshot; }

namespace Daydream
{
	class DaydreamWindow;
	class ImGuiLayer;
	class WindowsGuiInput;

	// ReverieGUI의 한 프레임을 만들어 렌더 스레드로 보낸다. ImGui를 걷어 낼 때까지 ImGuiLayer 위에 함께 그린다.
	// 마우스와 키보드는 이 UI가 쓰는 것만 가져오고 나머지는 ImGui와 엔진으로 간다.
	class GuiLayer : public Layer
	{
	public:
		GuiLayer(DaydreamWindow& _window, ImGuiLayer& _imGuiLayer);
		~GuiLayer() override;

		void OnAttach() override;

		// BeginGui와 EndGui 사이에서 모든 레이어의 OnGuiRender를 부른다
		Reverie::Context& BeginGui(Float32 _deltaTime);
		void EndGui();
		// EndGui에서 만든 그림을 그린다. EndGui는 렌더 타겟을 열기 전에, 이것은 연 뒤에 부른다
		void RenderGui();

		// 마우스가 이 UI의 창 위에 있거나 여기서 누르고 있는지. true인 동안 ImGui는 마우스를 쓰지 않는다
		bool OwnsMouse() const;
	private:
		DaydreamWindow& window;
		ImGuiLayer& imGuiLayer;

		UniquePtr<Reverie::Context> context;
		UniquePtr<WindowsGuiInput> input; // context를 쓰므로 먼저 지워져야 한다
		UniquePtr<Reverie::DrawDataSnapshot> snapshot; // EndGui와 RenderGui 사이에만 있다
	};
}
