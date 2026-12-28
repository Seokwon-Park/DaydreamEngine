#include "DaydreamPCH.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Daydream/Graphics/Core/UploadQueue.h"

#include "Daydream/Scene/Scene.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"

#include "Daydream/Graphics/Resources/Mesh.h"


namespace Daydream
{
	//Renderer* Renderer::instance = nullptr;

	void Renderer::Init(RenderDevice& _device)
	{
		renderDevice = &_device;

		// 초기 데이터를 올리는 명령이 다음 프레임에 기록되므로 한 프레임 더 기다린다.
		// 메인 창 밖의 창들은 메인 창의 명령 뒤에 제출되어 메인 창의 펜스로는 끝났는지 알 수 없으므로 또 한 프레임 더 기다린다
		DeletionQueue::Init(MaxFramesInFlight + 2);

		renderContext = renderDevice->CreateContext();

		frameResources = MakeUnique<FrameResources>(_device);
		// 업로드 버퍼는 메인 스레드가 바로 쓰므로 GPU가 다 읽은 뒤에 다시 내줘야 한다.
		// 복사는 다음 프레임에 기록되고(+1), 렌더 스레드는 메인 스레드보다, GPU는 렌더 스레드보다 늦다
		_device.GetUploadQueue().SetReuseDelay(1 + MaxCommandListsInFlight + MaxFramesInFlight);

		commandQueues.Resize(MaxCommandListsInFlight);
		for (auto& commandList : commandQueues)
		{
			commandList = MakeUnique<RenderCommandQueue>();
		}

		// memory_order_relaxed는 동기화 순서가 중요하지 않은 단순 초기화에 사용
		for (auto& queueBusy : commandQueueBusyFlags)
		{
			queueBusy.store(false, std::memory_order_relaxed);
		}

		recordingQueueIndex = 0;
		recorder.queue = commandQueues[recordingQueueIndex].Get();

		renderThread = MakeUnique<RenderThread>();
		if (useRenderThread)
		{
			renderThread->Start();
		}
	}

	void Renderer::PostInit(ShaderPipeline* _resizePipeline, const Mesh* _quadMesh)
	{
		if (useRenderThread)
		{
			renderContext->EnableThreadedRendering();
		}

		renderContext->SetMipGenerationAssets(_resizePipeline, _quadMesh);
	}

	void Renderer::Shutdown()
	{
		if (renderDevice == nullptr)
		{
			return;
		}

		EnableRenderThread(false);
		renderThread = nullptr;

		frameResources.Reset();
		renderDevice->GetUploadQueue().Clear();
		// 실행되지 못한 명령이 리소스를 붙잡고 있을 수 있으므로 먼저 버린다
		recorder.queue = nullptr;
		commandQueues.Clear();

		// 장치와 컨텍스트가 살아 있는 동안 남은 리소스를 모두 삭제
		renderDevice->WaitIdle();
		renderDevice->ClearCaches();
		DeletionQueue::Shutdown();

		renderContext.Reset();
		windowSwapchainMap.Clear();
		renderDevice = nullptr;
		//delete instance;
		//instance = nullptr;
	}

	void Renderer::WaitGPUIdle()
	{
		if (renderDevice != nullptr)
		{
			renderDevice->WaitIdle();
		}
	}

	bool Renderer::CreateSwapchain(DaydreamWindow& _window)
	{
		SwapchainDesc desc;
		desc.width = _window.GetWidth();
		desc.height = _window.GetHeight();
		desc.imageCount = Renderer::MaxFramesInFlight;
		desc.format = RenderFormat::R8G8B8A8_UNORM;
		desc.isFullscreen = false;
		desc.isVSync = _window.IsVSync();

		UniquePtr<Swapchain> swapchain = renderDevice->CreateSwapchain(_window.GetOSWindow(), desc);
		if (swapchain == nullptr) return false;
		windowSwapchainMap.Add(&_window, Move(swapchain));
		return true;
	}

	void Renderer::OnSwapchainResize(DaydreamWindow* _window, UInt32 _width, UInt32 _height)
	{
		//renderContext->SetViewport(0, 0, _width, _height);
		Swapchain* swapchain = windowSwapchainMap[_window].Get();
		// 렌더 스레드가 앞 프레임을 그리는 동안 크기가 바뀌지 않도록 명령으로 보낸다
		recorder.Record([swapchain, _width, _height](RenderContext&)
			{
				swapchain->ResizeSwapchain(_width, _height);
			});
	}

	void Renderer::SetVSync(DaydreamWindow* _window, bool _enabled)
	{
		_window->SetVSync(_enabled);
		Swapchain* swapchain = windowSwapchainMap[_window].Get();
		// 렌더 스레드가 화면에 내는 동안 바뀌지 않도록 명령으로 보낸다
		recorder.Record([swapchain, _enabled](RenderContext&)
			{
				swapchain->SetVSync(_enabled);
			});
	}

	void Renderer::EnableRenderThread(bool _enabled)
	{
		if (renderThread)
		{
			if (_enabled)
			{
				renderThread->Start();
			}
			else
			{
				// 제출한 명령을 모두 실행한 뒤에 멈춘다
				renderThread->Stop();
			}
		}
		useRenderThread = _enabled;
	}

	void Renderer::WaitForRenderThread()
	{
		if (useRenderThread && renderThread)
		{
			renderThread->WaitIdle();
		}
	}

	void Renderer::BeginFrame(DaydreamWindow* _window)
	{
		Swapchain* swapchain = windowSwapchainMap[_window].Get();
		const UInt32 frame = currentLoop;
		recorder.Record([swapchain, frame](RenderContext& _context)
			{
				swapchain->BeginFrame();
				_context.AcquireResources();
				// 방금 (frame - MaxFramesInFlight)번 프레임까지 GPU 작업이 끝난 것을 확인했다
				DeletionQueue::Flush(frame);
				_context.SetActiveCommandList(swapchain->GetCurrentCommandList());
				//clear CapturedBuffer Safe
				//renderContext->ReleaseCapturedBuffer();
			});
	}

	void Renderer::BeginFrame(Swapchain* _swapchain)
	{
		recorder.Record([_swapchain](RenderContext& _context)
			{
				_swapchain->BeginFrame();
				_context.SetActiveCommandList(_swapchain->GetCurrentCommandList());
			});
	}

	void Renderer::EndFrame(DaydreamWindow* _window)
	{
		EndFrame(windowSwapchainMap[_window].Get());
	}

	void Renderer::EndFrame(Swapchain* _swapchain)
	{
		recorder.Record([_swapchain](RenderContext&)
			{
				_swapchain->EndFrame();
				_swapchain->Present();
			});
	}

	void Renderer::Submit()
	{
		// 현재 메인스레드가 작성한 큐의 인덱스와 포인터 가져오기
		const UInt32 submittedQueueIndex = recordingQueueIndex;
		RenderCommandQueue* submittedQueue = commandQueues[submittedQueueIndex].Get();

		if (useRenderThread && renderThread)
		{
			// 큐의 상태를 사용중으로 잠금
			// memory_order_release는 이 시점 이전의 모든 메모리 기록이 다른 스레드에게 확실히 보이도록 보장
			commandQueueBusyFlags[submittedQueueIndex].store(true, std::memory_order_release);

			// 메인 스레드가 만든 리소스를 렌더 스레드에서 쓸 수 있게 한다
			renderContext->PublishResources();

			// 렌더스레드에 비동기 실행 요청 + 작업이 끝나면 실행할 함수
			renderThread->Submit(submittedQueue, renderContext.Get(), [submittedQueueIndex]()
				{
					// [렌더 스레드에서 실행됨] 작업이 끝났으므로 큐 상태를 '사용 가능(false)'으로 변경
					// 메인 스레드가 신호를 놓치지 않도록 잠근 상태에서 바꾼다
					{
						std::lock_guard<std::mutex> lock(commandQueueStateMutex);
						commandQueueBusyFlags[submittedQueueIndex].store(false, std::memory_order_release);
					}
					// wait하고 있을 commandQueueStateCV에게 작업이 끝났음을 알림
					commandQueueStateCV.notify_all();
				});

			// 새로 명령을 추가할 큐의 인덱스로 업데이트
			recordingQueueIndex = (recordingQueueIndex + 1) % MaxCommandListsInFlight;
			recorder.queue = commandQueues[recordingQueueIndex].Get();
			std::unique_lock<std::mutex> lock(commandQueueStateMutex);
			commandQueueStateCV.wait(lock, []()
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
			submittedQueue->Execute(*renderContext);
		}
		currentLoop += 1;
		frameResources->SetRecordingFrame(currentLoop);
		DeletionQueue::SetRecordingFrame(currentLoop);
		renderDevice->SetRecordingFrame(currentLoop);
	}
}
