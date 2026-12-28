#include "DaydreamPCH.h"
#include "Gui.h"

#include "ReverieGUI/ReverieGUI.h"

#include "Daydream/Core/Window.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "GuiRenderer.h"

#include "Liminal/Liminal.h"
#include "Platform/Liminal/LiminalWindow.h"
#include "ReverieLiminal.h"

namespace Daydream
{
	namespace
	{
		Array<UInt8> ReadBinaryFile(const char* _path)
		{
			std::ifstream file(_path, std::ios::binary | std::ios::ate);   // 끝에서 열어 크기를 먼저 안다
			if (!file) return {};

			Array<UInt8> bytes(static_cast<UInt32>(file.tellg()));
			file.seekg(0);
			file.read(reinterpret_cast<char*>(bytes.Data()), bytes.Size());
			return bytes;
		}
	}

	Gui::Gui(DaydreamWindow& _window, RenderDevice& _device)
		: window(_window), device(_device), guiRenderer(_device.CreateGuiRenderer()), context(MakeUnique<Reverie::Context>())
	{
		if (context->AddFont(ReadBinaryFile("Asset/Font/NotoSansKR-Regular.ttf"), 18.0f) == nullptr)
		{
			DAYDREAM_CORE_ERROR("Failed to load the GUI font!");
		}

		platform = MakeUnique<Reverie::LiminalPlatform>(*context, *static_cast<Liminal::Window*>(window.GetNativeWindow()), true);
		platform->EnableDetaching();
		window.SetEventFilter([this](const Liminal::Event& _event) { return platform->HandleEvent(_event); });
	}

	Gui::~Gui()
	{
		window.SetEventFilter(nullptr);
	}

	void Gui::BeginGui(Float32 _deltaTime)
	{
		context->BeginFrame(_deltaTime, { static_cast<Float32>(window.GetWidth()), static_cast<Float32>(window.GetHeight()) });
	}

	void Gui::EndGui(CommandRecorder& _recorder, const Swapchain& _swapchain)
	{
		context->EndFrame();
		platform->Update();

		// 다음 프레임을 만드는 동안 렌더 스레드가 그릴 수 있게 복사해서 넘긴다
		snapshot = MakeUnique<Reverie::DrawDataSnapshot>(context->GetDrawData());
		_recorder.Record([renderer = guiRenderer.Get(), drawing = snapshot.Get(), swapchain = &_swapchain](RenderContext& _context)
			{
				// UI를 만든 뒤에 창의 크기가 바뀌었으면 실제로 그릴 화면에 맞춘다
				drawing->SetDisplaySize({ static_cast<Float32>(swapchain->GetWidth()), static_cast<Float32>(swapchain->GetHeight()) });
				renderer->Prepare(_context.GetActiveCommandList(), drawing->Get(), 0);
			});
	}

	void Gui::RenderGui(CommandRecorder& _recorder)
	{
		// 앞에서 보낸 Prepare가 같은 그림을 쓰므로, 다 그린 뒤에 지워지도록 여기서 넘긴다
		_recorder.Record([renderer = guiRenderer.Get(), drawing = Move(snapshot)](RenderContext& _context)
			{
				renderer->Render(_context.GetActiveCommandList(), drawing->Get(), 0);
			});
	}

	void Gui::RenderDetachedWindows(Renderer& _renderer)
	{
		CommandRecorder& recorder = _renderer.GetRecorder();
		const std::span<const Reverie::LiminalDetachedWindow> windows = platform->GetDetachedWindows();
		detachedTargets.Resize(static_cast<UInt32>(windows.size()));
		for (UInt32 i = 0; i < windows.size(); i++)
		{
			DetachedTarget& target = detachedTargets[i];
			Liminal::Window* window = windows[i].window;
			if (windows[i].content == nullptr)
			{
				// 메인 창에 다시 그린 뒤에 사라지게 해서, 메인 창으로 돌아가는 패널이 깜빡이지 않게 한다
				if (target.isRevealed)
				{
					recorder.Record([window](RenderContext&) { window->SetCloaked(true); });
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
				_renderer.WaitForRenderThread();
				target.swapchain = device.CreateSwapchain(LiminalWindow::GetOSHandle(*window), desc);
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
					recorder.Record([swapchain, width, height](RenderContext&) { swapchain->ResizeSwapchain(width, height); });
				}
				target.width = width;
				target.height = height;
			}

			const UInt32 index = i + 1; // 0은 메인 창이다
			UniquePtr<Reverie::DrawDataSnapshot> drawing = MakeUnique<Reverie::DrawDataSnapshot>(content.drawData);
			_renderer.BeginFrame(*swapchain);
			recorder.Record([renderer = guiRenderer.Get(), drawing = drawing.Get(), swapchain, index](RenderContext& _context)
				{
					drawing->SetDisplaySize({ static_cast<Float32>(swapchain->GetWidth()), static_cast<Float32>(swapchain->GetHeight()) });
					renderer->Prepare(_context.GetActiveCommandList(), drawing->Get(), index);
				});
			const UInt32 background = content.background.rgba;
			recorder.BeginRendering(*swapchain, Color((background & 0xFF) / 255.0f, (background >> 8 & 0xFF) / 255.0f, (background >> 16 & 0xFF) / 255.0f, 1.0f));
			recorder.Record([renderer = guiRenderer.Get(), drawing = Move(drawing), index](RenderContext& _context)
				{
					renderer->Render(_context.GetActiveCommandList(), drawing->Get(), index);
				});
			recorder.EndRendering(RenderingInfo());
			_renderer.EndFrame(*swapchain);

			if (!target.isRevealed)
			{
				recorder.Record([window](RenderContext&) { window->SetCloaked(false); });
				target.isRevealed = true;
			}
		}
	}
}
