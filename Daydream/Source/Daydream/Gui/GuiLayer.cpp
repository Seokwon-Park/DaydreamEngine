#include "DaydreamPCH.h"
#include "GuiLayer.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Daydream/Core/Application.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/ImGui/ImGuiLayer.h"
#include "GuiRenderer.h"

#include "Platform/OSWindows/WindowsGuiInput.h"

namespace Daydream
{
	namespace
	{
		std::vector<std::uint8_t> ReadBinaryFile(const char* _path)
		{
			std::ifstream file(_path, std::ios::binary);
			return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(file), {});
		}
	}

	GuiLayer::GuiLayer()
		: Layer("GuiLayer")
	{
	}

	GuiLayer::~GuiLayer() = default;

	void GuiLayer::OnAttach()
	{
		context = MakeUnique<Reverie::Context>();
		if (context->AddFont(ReadBinaryFile("Asset/Font/NotoSansKR-Regular.ttf"), 18.0f) == nullptr)
		{
			DAYDREAM_CORE_ERROR("Failed to load the GUI font!");
		}
		input = MakeUnique<WindowsGuiInput>(*context, Application::GetInstance().GetMainWindow().GetOSWindow());
	}

	Reverie::Context& GuiLayer::BeginGui(Float32 _deltaTime)
	{
		const DaydreamWindow& window = Application::GetInstance().GetMainWindow();
		context->BeginFrame(_deltaTime, { static_cast<Float32>(window.GetWidth()), static_cast<Float32>(window.GetHeight()) });
		return *context;
	}

	void GuiLayer::EndGui()
	{
		context->EndFrame();

		// 이 UI를 눌렀으면 ImGui에서 편집하던 것을 끝낸다. ImGui는 그 누름을 받지 못해 스스로 알 수 없다
		ImGuiLayer* imGuiLayer = Application::GetInstance().GetImGuiLayer();
		const auto& pressed = context->GetInput().mousePressed;
		if (input->OwnsMouse() && std::find(pressed.begin(), pressed.end(), true) != pressed.end())
		{
			imGuiLayer->ReleaseFocus();
		}
		input->Update(imGuiLayer->WantsTextInput());

		// 다음 프레임을 만드는 동안 렌더 스레드가 그릴 수 있게 복사해서 넘긴다
		const Swapchain* swapchain = Renderer::GetSwapchain(Application::GetInstance().GetMainWindowPtr());
		snapshot = MakeUnique<Reverie::DrawDataSnapshot>(context->GetDrawData());
		Renderer::EnqueueCommand([drawing = snapshot.Get(), swapchain]()
			{
				// UI를 만든 뒤에 창의 크기가 바뀌었으면 실제로 그릴 화면에 맞춘다
				drawing->SetDisplaySize({ static_cast<Float32>(swapchain->GetWidth()), static_cast<Float32>(swapchain->GetHeight()) });
				Renderer::GetGuiRenderer()->Prepare(Renderer::GetActiveCommandList(), drawing->Get());
			});
	}

	void GuiLayer::RenderGui()
	{
		// 앞에서 보낸 Prepare가 같은 그림을 쓰므로, 다 그린 뒤에 지워지도록 여기서 넘긴다
		Renderer::EnqueueCommand([drawing = std::move(snapshot)]()
			{
				Renderer::GetGuiRenderer()->Render(Renderer::GetActiveCommandList(), drawing->Get());
			});
	}

	bool GuiLayer::OwnsMouse() const
	{
		return input != nullptr && input->OwnsMouse();
	}
}
