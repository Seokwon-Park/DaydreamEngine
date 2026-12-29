#pragma once

#include "CommandRecorder.h"
#include "FrameResources.h"
#include "RenderCommandQueue.h"
#include "RenderThread.h"
#include "TextureReadback.h"

#include "Daydream/Core/Window.h"
#include "Daydream/Graphics/Core/RenderContext.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Core/Swapchain.h"

namespace Daydream
{
	// 프레임을 시작하고 끝내고, 적어 둔 명령을 렌더 스레드로 보낸다. 창마다 스왑체인을 갖는다.
	// 무엇을 그리는지는 모른다. 그리는 쪽이 GetRecorder로 명령을 적는다. 메인 스레드에서만 부른다
	class Renderer
	{
	public:
		static constexpr UInt32 MaxFramesInFlight = 3;
		static constexpr UInt32 MaxCommandListsInFlight = 3;
		static constexpr UInt32 ReadbackDelay = 2;   // 이만큼 프레임을 더 그리면 ReadTexture와 ReadWindow의 그림이 채워진다

		// 장치는 이것보다 오래 살아야 한다. 렌더 스레드를 쓰지 않으면 Submit을 부른 스레드가 명령을 실행한다
		Renderer(RenderDevice& _device, bool _useRenderThread);
		// GPU가 다 그리기를 기다린 뒤, 삭제를 미뤄 둔 리소스까지 모두 지운다. 리소스를 가진 것들을 먼저 지우고 부른다
		~Renderer();

		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;

		// 기본 에셋을 만든 뒤, 첫 프레임 전에 한 번 부른다. 받은 둘은 D3D12가 밉을 만들 때 쓴다
		void PostInit(ShaderPipeline* _resizePipeline, const Mesh* _quadMesh);

		bool CreateSwapchain(DaydreamWindow& _window);
		const Swapchain& GetSwapchain(DaydreamWindow& _window) { return FindSwapchain(_window); }
		void OnSwapchainResize(DaydreamWindow& _window, UInt32 _width, UInt32 _height);
		void SetVSync(DaydreamWindow& _window, bool _enabled); // 지금 켜져 있는지는 창의 IsVSync로 안다

		void BeginFrame(DaydreamWindow& _window);
		void EndFrame(DaydreamWindow& _window);

		// 메인 창 말고 다른 창에도 그릴 때 쓴다. 메인 창의 BeginFrame과 EndFrame이 끝난 뒤, Submit 전에 부른다
		void BeginFrame(Swapchain& _swapchain);
		void EndFrame(Swapchain& _swapchain);

		void Submit();

		// 그림을 CPU로 가져온다. BeginFrame과 EndFrame 사이에서 부른다. GPU를 기다리느라 한 프레임이 느려진다.
		// 지금까지 적은 명령이 _texture의 왼쪽 위 _width x _height에 그린 것. R8G8B8A8_UNORM만 된다
		SharedPtr<TextureReadback> ReadTexture(const Texture2D& _texture, UInt32 _width, UInt32 _height);
		// 이번 프레임에 창에 그릴 것 전체
		SharedPtr<TextureReadback> ReadWindow(DaydreamWindow& _window);

		CommandRecorder& GetRecorder() { return recorder; }
		FrameResources& GetFrameResources() { return *frameResources; }

		// 제출한 명령을 렌더 스레드가 모두 실행할 때까지 기다린다.
		// 메인 스레드가 그래픽 장치를 직접 써야 할 때만 부를 것. 렌더 스레드를 쓰지 않으면 바로 돌아온다
		void WaitForRenderThread();
		// 제출한 명령을 모두 실행한 뒤 렌더 스레드를 끝낸다. 그리는 데 쓰던 것을 지우기 전에 부른다
		void StopRenderThread();
	private:
		struct WindowReadback
		{
			DaydreamWindow* window;
			SharedPtr<TextureReadback> readback;
		};

		Swapchain& FindSwapchain(DaydreamWindow& _window) { return *swapchains[&_window]; }

		RenderDevice& device;
		UniquePtr<RenderContext> context;
		UniquePtr<FrameResources> frameResources;
		HashMap<DaydreamWindow*, UniquePtr<Swapchain>> swapchains;

		Array<WindowReadback> windowReadbacks;         // 이번 프레임의 EndFrame에서 복사한다
		Array<SharedPtr<TextureReadback>> readbacks;   // 복사는 적었고, 다음 프레임에 GPU가 끝내면 읽는다

		CommandRecorder recorder; // 지금 적고 있는 큐를 가리킨다
		Array<UniquePtr<RenderCommandQueue>> commandQueues;
		UInt32 recordingQueueIndex = 0;
		UInt32 recordingFrame = 0;

		// 큐마다 렌더 스레드가 쓰고 있는지. 메인 스레드는 다음에 적을 큐가 빌 때까지 기다린다
		std::atomic<bool> commandQueueBusyFlags[MaxCommandListsInFlight] = {};
		Mutex commandQueueStateMutex;
		ConditionVariable commandQueueStateCV;

		bool useRenderThread;
		RenderThread renderThread;
	};
}
