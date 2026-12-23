#include "DaydreamPCH.h"
#include "GuiLayer.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Daydream/Core/Application.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "GuiRenderer.h"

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
		if (Renderer::GetGuiRenderer() == nullptr) return;

		context = MakeUnique<Reverie::Context>();
		if (context->AddFont(ReadBinaryFile("Asset/Font/NotoSansKR-Regular.ttf"), 18.0f) == nullptr)
		{
			DAYDREAM_CORE_ERROR("Failed to load the GUI font!");
		}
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

		// 다음 프레임을 만드는 동안 렌더 스레드가 그릴 수 있게 복사해서 넘긴다
		const Swapchain* swapchain = Renderer::GetSwapchain(Application::GetInstance().GetMainWindowPtr());
		Renderer::EnqueueCommand([snapshot = MakeUnique<Reverie::DrawDataSnapshot>(context->GetDrawData()), swapchain]()
			{
				// UI를 만든 뒤에 창의 크기가 바뀌었으면 실제로 그릴 화면에 맞춘다
				snapshot->SetDisplaySize({ static_cast<Float32>(swapchain->GetWidth()), static_cast<Float32>(swapchain->GetHeight()) });
				Renderer::GetGuiRenderer()->Render(Renderer::GetActiveCommandList(), snapshot->Get());
			});
	}
}
