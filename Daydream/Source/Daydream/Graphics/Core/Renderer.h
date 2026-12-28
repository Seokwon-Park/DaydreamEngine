#pragma once

#include "Base/StringID.h"
#include "CommandRecorder.h"
#include "FrameResources.h"
#include "RenderCommandList.h"
#include "RenderCommandQueue.h"
#include "RenderThread.h"

#include "Daydream/Core/Window.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Core/RenderContext.h"
#include "Daydream/Graphics/Core/Swapchain.h"
#include "Daydream/Graphics/Camera/Camera.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"

namespace Daydream
{
	struct Scene;
	class Renderer
	{
	public:
		static constexpr UInt32 MaxFramesInFlight = 3;
		static constexpr UInt32 MaxCommandListsInFlight = 3;


		static void Init(RenderDevice& _device); // 장치는 Shutdown을 부를 때까지 살아 있어야 한다
		static void PostInit(ShaderPipeline* _resizePipeline, const Mesh* _quadMesh); // 둘은 D3D12가 밉을 만들 때 쓴다
		static void Shutdown();

		static void WaitGPUIdle();

		static bool CreateSwapchain(DaydreamWindow& _window);
		static const Swapchain* GetSwapchain(DaydreamWindow* _window) { return windowSwapchainMap[_window].Get(); }
		static void OnSwapchainResize(DaydreamWindow* _window, UInt32 _width, UInt32 _height);
		static void SetVSync(DaydreamWindow* _window, bool _enabled); // 지금 켜져 있는지는 창의 IsVSync로 안다

		static void BeginFrame(DaydreamWindow* _window);
		static void EndFrame(DaydreamWindow* _window);

		// 메인 창 말고 다른 창에도 그릴 때 쓴다. 메인 창의 BeginFrame과 EndFrame이 끝난 뒤, Submit 전에 부른다
		static void BeginFrame(Swapchain* _swapchain);
		static void EndFrame(Swapchain* _swapchain);

		static void EnableRenderThread(bool _enabled);

		// 제출한 명령을 렌더 스레드가 모두 실행할 때까지 기다린다.
		// 메인 스레드가 그래픽 장치를 직접 써야 할 때만 부를 것. 렌더 스레드가 꺼져 있으면 바로 돌아온다
		static void WaitForRenderThread();
		static bool IsRenderThreadEnabled() { return useRenderThread; }

		static void Submit();


		inline static UInt32 GetCurrentLoop() { return currentLoop; }

		//static Renderer& Get() { return *instance; }
		static CommandRecorder& GetRecorder() { return recorder; }
		static FrameResources& GetFrameResources() { return *frameResources; }
	private:
		Renderer() = default;

		inline static RenderDevice* renderDevice = nullptr;
		inline static UniquePtr<RenderContext> renderContext = nullptr;

		inline static UniquePtr<FrameResources> frameResources;
		////////////////////////////////////////////////////////////////// 
		// RenderThread
		////////////////////////////////////////////////////////////////// 
		inline static bool useRenderThread = true;

		inline static CommandRecorder recorder; // 지금 적고 있는 큐를 가리킨다
		inline static Array<UniquePtr<RenderCommandQueue>> commandQueues;
		//이 큐가 현재 렌더 스레드에서 사용중인지
		inline static std::atomic<bool> commandQueueBusyFlags[MaxCommandListsInFlight];
		// 렌더스레드와 충돌 방지
		inline static std::mutex commandQueueStateMutex;
		inline static std::condition_variable commandQueueStateCV;

		inline static UniquePtr<RenderThread> renderThread = nullptr;
		inline static UInt32 recordingQueueIndex = 0;
		//////////////////////////////////////////////////////////////////////////////////

		inline static UInt32 currentLoop = 0;

		inline static HashMap<DaydreamWindow*, UniquePtr<Swapchain>> windowSwapchainMap;


	};
}


