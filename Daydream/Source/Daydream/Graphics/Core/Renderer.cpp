#include "DaydreamPCH.h"
#include "Renderer.h"

#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Daydream/Graphics/Core/UploadQueue.h"
#include "Daydream/Graphics/Resources/Buffer.h"

namespace Daydream
{
	Renderer::Renderer(RenderDevice& _device, bool _useRenderThread)
		: device(_device), context(_device.CreateContext()), frameResources(MakeUnique<FrameResources>(_device)), useRenderThread(_useRenderThread)
	{
		// 초기 데이터를 올리는 명령이 다음 프레임에 기록되므로 한 프레임 더 기다린다.
		// 메인 창 밖의 창들은 메인 창의 명령 뒤에 제출되어 메인 창의 펜스로는 끝났는지 알 수 없으므로 또 한 프레임 더 기다린다
		device.GetDeletionQueue().Open(MaxFramesInFlight + 2);

		// 업로드 버퍼는 메인 스레드가 바로 쓰므로 GPU가 다 읽은 뒤에 다시 내줘야 한다.
		// 복사는 다음 프레임에 기록되고(+1), 렌더 스레드는 메인 스레드보다, GPU는 렌더 스레드보다 늦다
		device.GetUploadQueue().SetReuseDelay(1 + MaxCommandListsInFlight + MaxFramesInFlight);

		commandQueues.Resize(MaxCommandListsInFlight);
		for (auto& commandQueue : commandQueues)
		{
			commandQueue = MakeUnique<RenderCommandQueue>(device);
		}
		recorder.queue = commandQueues[recordingQueueIndex].Get();

		if (useRenderThread && !renderThread.Start())
		{
			DAYDREAM_CORE_WARN("Could not create the render thread. Everything is drawn on the main thread");
			useRenderThread = false;
		}
	}

	Renderer::~Renderer()
	{
		StopRenderThread();

		for (const SharedPtr<TextureReadback>& readback : readbacks) readback->buffer = nullptr;   // 받아 간 쪽이 장치보다 오래 가질 수 있다
		frameResources.Reset();
		device.GetUploadQueue().Clear();
		// 실행되지 못한 명령이 리소스를 붙잡고 있을 수 있으므로 먼저 버린다
		commandQueues.Clear();

		// 장치와 컨텍스트가 살아 있는 동안 남은 리소스를 모두 삭제
		device.WaitIdle();
		device.ClearCaches();
		device.GetDeletionQueue().Close();

		context.Reset();
		swapchains.Clear();
	}

	void Renderer::PostInit(ShaderPipeline* _resizePipeline, const Mesh* _quadMesh)
	{
		if (useRenderThread && !context->EnableThreadedRendering())
		{
			DAYDREAM_CORE_WARN("The render thread can't be used. Everything is drawn on the main thread");
			StopRenderThread();
		}

		context->SetMipGenerationAssets(_resizePipeline, _quadMesh);
	}

	bool Renderer::CreateSwapchain(DaydreamWindow& _window)
	{
		SwapchainDesc desc;
		desc.width = _window.GetWidth();
		desc.height = _window.GetHeight();
		desc.imageCount = MaxFramesInFlight;
		desc.format = RenderFormat::R8G8B8A8_UNORM;
		desc.isFullscreen = false;
		desc.isVSync = _window.IsVSync();

		UniquePtr<Swapchain> swapchain = device.CreateSwapchain(_window.GetOSWindow(), desc);
		if (swapchain == nullptr) return false;
		swapchains.Add(&_window, Move(swapchain));
		return true;
	}

	void Renderer::OnSwapchainResize(DaydreamWindow& _window, UInt32 _width, UInt32 _height)
	{
		// 렌더 스레드가 앞 프레임을 그리는 동안 크기가 바뀌지 않도록 명령으로 보낸다
		recorder.Record([swapchain = &FindSwapchain(_window), _width, _height](RenderContext&)
			{
				swapchain->ResizeSwapchain(_width, _height);
			});
	}

	void Renderer::SetVSync(DaydreamWindow& _window, bool _enabled)
	{
		_window.SetVSync(_enabled);
		// 렌더 스레드가 화면에 내는 동안 바뀌지 않도록 명령으로 보낸다
		recorder.Record([swapchain = &FindSwapchain(_window), _enabled](RenderContext&)
			{
				swapchain->SetVSync(_enabled);
			});
	}

	void Renderer::BeginFrame(DaydreamWindow& _window)
	{
		recorder.Record([swapchain = &FindSwapchain(_window), deletionQueue = &device.GetDeletionQueue(), frame = recordingFrame](RenderContext& _context)
			{
				swapchain->BeginFrame();
				_context.AcquireResources();
				// 방금 (frame - MaxFramesInFlight)번 프레임까지 GPU 작업이 끝난 것을 확인했다
				deletionQueue->Flush(frame);
				_context.SetActiveCommandList(swapchain->GetCurrentCommandList());
			});

		// OpenGL은 프레임을 시작한 뒤에만 쓸 수 있으므로, 앞 프레임에서 복사한 것을 여기서 읽는다
		if (!readbacks.IsEmpty())
		{
			recorder.Record([&device = device, readbacks = Move(readbacks)](RenderContext&)
				{
					device.WaitIdle();
					for (const SharedPtr<TextureReadback>& readback : readbacks) readback->Read();
				});
			readbacks.Clear();
		}
	}

	SharedPtr<TextureReadback> Renderer::ReadTexture(const Texture2D& _texture, UInt32 _width, UInt32 _height)
	{
		SharedPtr<TextureReadback> readback = MakeShared<TextureReadback>(device);
		recorder.Record([readback, texture = _texture.GetGPUTexture(), _width, _height](RenderContext& _context)
			{
				readback->Copy(_context, *texture, _width, _height, false);
			});
		readbacks.Add(readback);
		return readback;
	}

	SharedPtr<TextureReadback> Renderer::ReadWindow(DaydreamWindow& _window)
	{
		SharedPtr<TextureReadback> readback = MakeShared<TextureReadback>(device);
		windowReadbacks.Add({ &_window, readback });
		return readback;
	}

	void Renderer::EndFrame(DaydreamWindow& _window)
	{
		for (UInt32 i = 0; i < windowReadbacks.Size(); i++)
		{
			if (windowReadbacks[i].window != &_window) continue;

			const SharedPtr<TextureReadback> readback = windowReadbacks[i].readback;
			recorder.Record([readback, swapchain = &FindSwapchain(_window)](RenderContext& _context)
				{
					GPUTexture* texture = swapchain->GetCurrentTexture();
					if (texture != nullptr) readback->Copy(_context, *texture, texture->GetWidth(), texture->GetHeight(), swapchain->IsBottomUp());
				});
			readbacks.Add(readback);
			windowReadbacks.RemoveAt(i--);
		}
		EndFrame(FindSwapchain(_window));
	}

	void Renderer::BeginFrame(Swapchain& _swapchain)
	{
		recorder.Record([swapchain = &_swapchain](RenderContext& _context)
			{
				swapchain->BeginFrame();
				_context.SetActiveCommandList(swapchain->GetCurrentCommandList());
			});
	}

	void Renderer::EndFrame(Swapchain& _swapchain)
	{
		recorder.Record([swapchain = &_swapchain](RenderContext&)
			{
				swapchain->EndFrame();
				swapchain->Present();
			});
	}

	void Renderer::WaitForRenderThread()
	{
		if (useRenderThread)
		{
			renderThread.WaitIdle();
		}
	}

	void Renderer::StopRenderThread()
	{
		renderThread.Stop();
		useRenderThread = false;
	}

	void Renderer::Submit()
	{
		// 현재 메인스레드가 작성한 큐의 인덱스와 포인터 가져오기
		const UInt32 submittedQueueIndex = recordingQueueIndex;
		RenderCommandQueue* submittedQueue = commandQueues[submittedQueueIndex].Get();

		if (useRenderThread)
		{
			// 큐의 상태를 사용중으로 잠금
			// memory_order_release는 이 시점 이전의 모든 메모리 기록이 다른 스레드에게 확실히 보이도록 보장
			commandQueueBusyFlags[submittedQueueIndex].store(true, std::memory_order_release);

			// 메인 스레드가 만든 리소스를 렌더 스레드에서 쓸 수 있게 한다
			context->PublishResources();

			// 렌더스레드에 비동기 실행 요청 + 작업이 끝나면 실행할 함수
			renderThread.Submit(submittedQueue, context.Get(), [this, submittedQueueIndex]()
				{
					// [렌더 스레드에서 실행됨] 작업이 끝났으므로 큐 상태를 '사용 가능(false)'으로 변경
					// 메인 스레드가 신호를 놓치지 않도록 잠근 상태에서 바꾼다
					{
						ScopedLock lock(commandQueueStateMutex);
						commandQueueBusyFlags[submittedQueueIndex].store(false, std::memory_order_release);
					}
					// 기다리고 있을 commandQueueStateCV에게 작업이 끝났음을 알림
					commandQueueStateCV.WakeAll();
				});

			// 새로 명령을 추가할 큐의 인덱스로 업데이트
			recordingQueueIndex = (recordingQueueIndex + 1) % MaxCommandListsInFlight;
			recorder.queue = commandQueues[recordingQueueIndex].Get();
			ScopedLock lock(commandQueueStateMutex);
			commandQueueStateCV.Wait(commandQueueStateMutex, [this]()
				{
					// 메인 스레드가 다음으로 쓰려고 하는 큐를, 렌더 스레드가 아직도 지우지 못하고있다면
					// 메인 스레드는 CPU를 점유하지 않고 여기서 대기
					// 렌더 스레드가 아까 제출할 콜백을 통해 false로 바꿔주면 깨어나서 다음 프레임 로직을 진행
					return !commandQueueBusyFlags[recordingQueueIndex].load(std::memory_order_acquire);
				});
		}
		else
		{
			// 렌더 스레드를 켰을 때와 같은 순서로, 모아 둔 것을 여기서 실행한다
			submittedQueue->Execute(*context);
		}

		recordingFrame += 1;
		frameResources->SetRecordingFrame(recordingFrame);
		device.SetRecordingFrame(recordingFrame);
	}
}
