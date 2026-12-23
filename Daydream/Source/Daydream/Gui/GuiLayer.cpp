#include "DaydreamPCH.h"
#include "GuiLayer.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Daydream/Core/Application.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/ImGui/ImGuiLayer.h"
#include "GuiRenderer.h"

#include "Platform/OSWindows/WindowsGuiInput.h"
#include "ReverieWin32.h"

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
				Renderer::GetGuiRenderer()->Prepare(Renderer::GetActiveCommandList(), drawing->Get(), 0);
			});
	}

	void GuiLayer::RenderGui()
	{
		// 앞에서 보낸 Prepare가 같은 그림을 쓰므로, 다 그린 뒤에 지워지도록 여기서 넘긴다
		Renderer::EnqueueCommand([drawing = std::move(snapshot)]()
			{
				Renderer::GetGuiRenderer()->Render(Renderer::GetActiveCommandList(), drawing->Get(), 0);
			});
	}

	void GuiLayer::RenderDetachedWindows()
	{
		const std::span<const Reverie::Win32DetachedWindow> windows = input->GetDetachedWindows();
		detachedTargets.Resize(static_cast<UInt32>(windows.size()));
		for (UInt32 i = 0; i < windows.size(); i++)
		{
			DetachedTarget& target = detachedTargets[i];
			HWND handle = windows[i].handle;
			if (windows[i].content == nullptr)
			{
				// 메인 창에 다시 그린 뒤에 사라지게 해서, 메인 창으로 돌아가는 패널이 깜빡이지 않게 한다
				if (target.isRevealed)
				{
					Renderer::EnqueueCommand([handle]() { Reverie::Win32Platform::SetRevealed(handle, false); });
					target.isRevealed = false;
				}
				target.isFailed = false;
				continue;
			}

			const Reverie::DetachedWindow& content = *windows[i].content;
			const UInt32 width = static_cast<UInt32>(content.rect.w);
			const UInt32 height = static_cast<UInt32>(content.rect.h);
			if (target.isFailed) continue;
			if (target.swapchain == nullptr)
			{
				SwapchainDesc desc;
				desc.width = width;
				desc.height = height;
				desc.imageCount = Renderer::MaxFramesInFlight;
				desc.format = RenderFormat::R8G8B8A8_UNORM;
				desc.isVSync = false; // 메인 창이 이미 기다린다. 창마다 기다리면 창의 수만큼 느려진다
				Renderer::WaitForRenderThread();
				target.swapchain = Swapchain::Create(handle, desc);
				if (target.swapchain == nullptr)
				{
					target.isFailed = true; // 이 창이 메인 창으로 돌아갈 때까지 다시 만들지 않는다
					continue;
				}
			}
			Swapchain* swapchain = target.swapchain.Get();
			if (target.width != width || target.height != height)
			{
				if (target.width != 0) // 방금 만든 것은 이미 이 크기다
				{
					Renderer::EnqueueCommand([swapchain, width, height]() { swapchain->ResizeSwapchain(width, height); });
				}
				target.width = width;
				target.height = height;
			}

			const UInt32 index = i + 1; // 0은 메인 창이다
			UniquePtr<Reverie::DrawDataSnapshot> drawing = MakeUnique<Reverie::DrawDataSnapshot>(content.drawData);
			Renderer::BeginFrame(swapchain);
			Renderer::EnqueueCommand([drawing = drawing.Get(), swapchain, index]()
				{
					drawing->SetDisplaySize({ static_cast<Float32>(swapchain->GetWidth()), static_cast<Float32>(swapchain->GetHeight()) });
					Renderer::GetGuiRenderer()->Prepare(Renderer::GetActiveCommandList(), drawing->Get(), index);
				});
			const UInt32 background = content.background.rgba;
			Renderer::BeginRendering(swapchain, Color((background & 0xFF) / 255.0f, (background >> 8 & 0xFF) / 255.0f, (background >> 16 & 0xFF) / 255.0f, 1.0f));
			Renderer::EnqueueCommand([drawing = std::move(drawing), index]()
				{
					Renderer::GetGuiRenderer()->Render(Renderer::GetActiveCommandList(), drawing->Get(), index);
				});
			Renderer::EndRendering(RenderingInfo());
			Renderer::EndFrame(swapchain);

			if (!target.isRevealed)
			{
				Renderer::EnqueueCommand([handle]() { Reverie::Win32Platform::SetRevealed(handle, true); });
				target.isRevealed = true;
			}
		}
	}

	bool GuiLayer::OwnsMouse() const
	{
		return input != nullptr && input->OwnsMouse();
	}
}
