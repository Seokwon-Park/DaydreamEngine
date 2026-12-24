#include "DaydreamPCH.h"
#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Renderer2D.h"

#include "Daydream/Scene/Scene.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"
#include "Daydream/Graphics/Utility/ShaderCompileHelper.h"

#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/Resources/Skybox.h"


namespace Daydream
{
	//Renderer* Renderer::instance = nullptr;

	bool Renderer::Init(RendererAPIType _API)
	{
		if (!InitRenderDevice(_API))
		{
			return false;
		}

		// 초기 데이터를 올리는 명령이 다음 프레임에 기록되므로 한 프레임 더 기다린다.
		// 메인 창 밖의 창들은 메인 창의 명령 뒤에 제출되어 메인 창의 펜스로는 끝났는지 알 수 없으므로 또 한 프레임 더 기다린다
		DeletionQueue::Init(MaxFramesInFlight + 2);

		renderContext = renderDevice->CreateContext();

		guiRenderer = renderDevice->CreateGuiRenderer();

		texturePool = MakeUnique<Texture2DPool>();
		pools.Add(texturePool.Get());
		uploadBufferPool = MakeUnique<UploadBufferPool>();
		// 업로드 버퍼는 메인 스레드가 바로 쓰므로 GPU가 다 읽은 뒤에 다시 내줘야 한다.
		// 복사는 다음 프레임에 기록되고(+1), 렌더 스레드는 메인 스레드보다, GPU는 렌더 스레드보다 늦다
		uploadBufferPool->Setup(1 + MaxCommandListsInFlight + MaxFramesInFlight, 100);
		pools.Add(uploadBufferPool.Get());
		constantBufferPool = MakeUnique<ConstantBufferPool>();
		pools.Add(constantBufferPool.Get());
		structuredBufferPool = MakeUnique<StructuredBufferPool>();
		pools.Add(structuredBufferPool.Get());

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

		renderThread = MakeUnique<RenderThread>();
		if (useRenderThread)
		{
			renderThread->Start();
		}

		/*	RenderCommand::Init(renderDevice.get());*/
		return ShaderCompileHelper::Init();
	}

	bool Renderer::InitRenderDevice(RendererAPIType _API)
	{
		renderDevice = RenderDevice::Create(_API);
		if (renderDevice == nullptr)
		{
			DAYDREAM_CORE_ERROR("Unsupported graphics API! ({0})", static_cast<Int32>(_API));
			return false;
		}
		if (!renderDevice->Init())
		{
			renderDevice.Reset();
			return false;
		}

		const RendererAPIInfo& info = renderDevice->GetAPIInfo();
		DAYDREAM_RENDERER_INFO("{}", info.APIName);
		DAYDREAM_RENDERER_INFO("  Vendor: {0}", info.vendor);
		DAYDREAM_RENDERER_INFO("  GPU Info: {0}", info.physicalDeviceInfo);
		DAYDREAM_RENDERER_INFO("  Version: {0}", info.version);
		return true;
	}

	void Renderer::PostInit()
	{
		if (useRenderThread)
		{
			renderContext->EnableThreadedRendering();
		}

		skybox = MakeUnique<Skybox>();
		skybox->CreateResources();
		EnqueuePreFrameCommand([]() {skybox->GenerateDefault(); });
	}

	void Renderer::Shutdown()
	{
		if (renderDevice == nullptr)
		{
			return;
		}

		//Renderer2D::Shutdown();
		ShaderCompileHelper::Shutdown();
		EnableRenderThread(false);
		renderThread = nullptr;

		pools.Clear();
		texturePool = nullptr;
		uploadBufferPool = nullptr;
		constantBufferPool = nullptr;
		structuredBufferPool = nullptr;

		skybox = nullptr;

		// 실행되지 못한 명령이 리소스를 붙잡고 있을 수 있으므로 먼저 버린다
		singleTimeCommandQueue = {};
		commandQueues.Clear();

		// 장치와 컨텍스트가 살아 있는 동안 남은 리소스를 모두 삭제
		renderDevice->WaitIdle();
		DeletionQueue::Shutdown();

		guiRenderer.Reset();
		renderContext.Reset();
		windowSwapchainMap.Clear();
		renderDevice.Reset();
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
		windowSwapchainMap.Add(&_window, std::move(swapchain));
		return true;
	}

	void Renderer::OnSwapchainResize(DaydreamWindow* _window, UInt32 _width, UInt32 _height)
	{
		//renderContext->SetViewport(0, 0, _width, _height);
		Swapchain* swapchain = windowSwapchainMap[_window].Get();
		// 렌더 스레드가 앞 프레임을 그리는 동안 크기가 바뀌지 않도록 명령으로 보낸다
		EnqueueCommand([swapchain, _width, _height]()
			{
				swapchain->ResizeSwapchain(_width, _height);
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
		EnqueueCommand([swapchain, frame]()
			{
				swapchain->BeginFrame();
				renderContext->AcquireResources();
				// 방금 (frame - MaxFramesInFlight)번 프레임까지 GPU 작업이 끝난 것을 확인했다
				DeletionQueue::Flush(frame);
				renderContext->SetActiveCommandList(swapchain->GetCurrentCommandList());
				//clear CapturedBuffer Safe
				//renderContext->ReleaseCapturedBuffer();
			});
	}

	void Renderer::BeginFrame(Swapchain* _swapchain)
	{
		EnqueueCommand([_swapchain]()
			{
				_swapchain->BeginFrame();
				renderContext->SetActiveCommandList(_swapchain->GetCurrentCommandList());
			});
	}

	void Renderer::EndFrame(DaydreamWindow* _window)
	{
		EndFrame(windowSwapchainMap[_window].Get());
	}

	void Renderer::EndFrame(Swapchain* _swapchain)
	{
		EnqueueCommand([_swapchain]()
			{
				_swapchain->EndFrame();
				_swapchain->Present();
			});
	}

	void Renderer::BeginRendering(const RenderingInfo& _renderingInfo)
	{
		EnqueueCommand([_renderingInfo]()
			{
				renderContext->BeginRendering(_renderingInfo);
			});
	}

	void Renderer::EndRendering(const RenderingInfo& _renderingInfo)
	{
		EnqueueCommand([_renderingInfo]()
			{
				renderContext->EndRendering(_renderingInfo);
			});
	}

	void Renderer::BeginRendering(DaydreamWindow* _window, Color _clearColor)
	{
		BeginRendering(windowSwapchainMap[_window].Get(), _clearColor);
	}

	void Renderer::BeginRendering(Swapchain* _swapchain, Color _clearColor)
	{
		EnqueueCommand([_swapchain, _clearColor]()
			{
				RenderingInfo renderingInfo{};
				renderingInfo.renderArea.width = _swapchain->GetWidth();
				renderingInfo.renderArea.height = _swapchain->GetHeight();

				AttachmentDesc desc;
				desc.view = _swapchain->GetCurrentRenderTargetView();
				desc.clearValue.colorClearValue = _clearColor;
				renderingInfo.colorAttachments.Add(desc);

				renderContext->BeginRendering(renderingInfo);
			});
	}

	//void Renderer::BeginRenderPass(const RenderPass>& _renderPass, const Framebuffer>& _framebuffer)
	//{
	//	EnqueueCommand([_renderPass, _framebuffer]()
	//		{
	//			renderContext->BeginRenderPass(_renderPass, _framebuffer);
	//		});
	//}
	//void Renderer::EndRenderPass(const RenderPass>& _renderPass)
	//{
	//	EnqueueCommand([_renderPass]()
	//		{
	//			renderContext->EndRenderPass(_renderPass);
	//		});
	//}

	//void Renderer::BeginSwapchainRenderPass(Swapchain* _swapchain)
	//{
	//	EnqueueCommand([_swapchain]()
	//		{
	//			renderContext->BeginRenderPass(_swapchain->GetRenderPass(), _swapchain->GetCurrentFramebuffer());
	//		});
	//}

	//void Renderer::EndSwapchainRenderPass(Swapchain* _swapchain)
	//{
	//	EnqueueCommand([_swapchain]()
	//		{
	//			renderContext->EndRenderPass(_swapchain->GetRenderPass());
	//		});
	//}

	void Renderer::BindPipelineState(const GraphicsPipelineState* _pipelineState)
	{
		EnqueueCommand([_pipelineState]()
			{
				renderContext->BindPipelineState(_pipelineState);
			});
	}



	void Renderer::BindShaderResourceView(const String& _name, const Texture* _texture)
	{
		BindShaderResourceView(_name, _texture->GetDefaultSRV(), _texture->GetSampler());
	}

	//void Renderer::SetTexture2D(const String& _name, const Texture2D> _texture)
	//{
	//	EnqueueCommand([_name, _texture]()
	//		{
	//			renderContext->SetTexture2D(_name, _texture);
	//		});
	//}
	//void Renderer::SetTextureCube(const String& _name, const TextureCube> _textureCube)
	//{
	//	EnqueueCommand([_name, _textureCube]()
	//		{
	//			renderContext->SetTextureCube(_name, _textureCube);
	//		});
	//}
	void Renderer::BindShaderResourceView(const String& _name, const TextureView* _textureView, const Sampler* _samplerState)
	{
		// [_name]으로 담으면 const String이 되어 이동되지 않고 복사되므로, 명령이 힙으로 가고 이름도 여러 번 복사된다
		EnqueueCommand([_name = _name, _textureView, _samplerState]()
			{
				renderContext->BindShaderResourceView(_name, _textureView, _samplerState);
			});
	}

	void Renderer::BindConstantBuffer(const String& _name, const ConstantBuffer* _buffer)
	{
		EnqueueCommand([_name = _name, _buffer]()
			{
				renderContext->BindConstantBuffer(_name, _buffer->GetGPUBuffer());
			});
	}

	void Renderer::BindStructuredBuffer(const String& _name, const StructuredBuffer* _buffer)
	{
		EnqueueCommand([_name = _name, _buffer]()
			{
				renderContext->BindStructuredBuffer(_name, _buffer->GetGPUBuffer());
			});
	}

	void Renderer::UpdateStructuredBuffer(StructuredBuffer* _buffer, const void* _data, UInt32 _size)
	{
		// Copied, because the render thread runs this later.
		EnqueueCommand([_buffer, data = ToArray(static_cast<const UInt8*>(_data), _size)]()
			{
				_buffer->UpdateData(data.Data(), static_cast<UInt32>(data.Size()));
			});
	}

	void Renderer::BindMesh(const Mesh* _mesh)
	{
		// 메시는 실행되기 전에 삭제될 수 있지만, 버퍼는 DeletionQueue가 GPU가 다 쓸 때까지 살려 둔다
		EnqueueCommand([vertexBuffer = _mesh->GetVertexBuffer(), indexBuffer = _mesh->GetIndexBuffer()]()
			{
				renderContext->BindVertexBuffer(vertexBuffer->GetGPUBuffer(), vertexBuffer->GetStride());
				renderContext->BindIndexBuffer(indexBuffer->GetGPUBuffer());
			});
	}

	void Renderer::BindMaterial(const Material* _material)
	{
		// 에디터가 머티리얼을 바꾸는 동안 렌더 스레드가 읽지 않도록 여기서 텍스처를 꺼내 둔다
		for (const auto& [name, texture] : _material->GetTextureBindings())
		{
			BindShaderResourceView(name, texture.cache);
		}
	}

	void Renderer::DrawIndexed(UInt32 _indexCount)
	{
		EnqueueCommand([_indexCount]()
			{
				renderContext->DrawIndexed(_indexCount);
			});
	}

	//void Renderer::RequestResizeFramebuffer(const const Framebuffer>& _framebuffer, UInt32 _width, UInt32 _height)
	//{
	//	EnqueuePreFrameCommand([_framebuffer, _width, _height]()
	//		{
	//			EnqueueCommand([_framebuffer, _width, _height]()
	//				{
	//					//_framebuffer->Recreate(_width, _height);
	//					DAYDREAM_RENDERER_INFO("Framebuffer is Recreated Width : {}, Height {}", _width, _height);
	//				}
	//			);
	//		});
	//}

	void Renderer::CopyBuffer(const Buffer* _src, const Buffer* _dst, UInt32 _copySize, UInt32 _srcOffset, UInt32 _dstOffset)
	{
		EnqueueCommand([_src, _dst, _copySize, _srcOffset, _dstOffset]()
			{
				renderContext->CopyBuffer(_src->GetGPUBuffer(), _dst->GetGPUBuffer(), _copySize, _srcOffset, _dstOffset);
			});
	}

	void Renderer::CopyBufferToTexture2D(const Buffer* _src, const Texture2D* _dst)
	{
		EnqueueCommand([_src, _dst]()
			{
				renderContext->CopyBufferToTexture(_src->GetGPUBuffer(), _dst->GetGPUTexture());
			});
	}


	void Renderer::CopyTexture2D(const Texture2D* _src, const Texture2D* _dst)
	{
		EnqueueCommand([_src, _dst]()
			{
				TextureCopyRegion region = {};
				region.extent[0] = _src->GetWidth();
				region.extent[1] = _src->GetHeight();
				region.extent[2] = 1; // 2D니까 깊이는 1

				region.srcSubresource.layerCount = 1; // 2D니까 레이어도 1
				renderContext->CopyTexture(_src->GetGPUTexture(), _dst->GetGPUTexture(), region);
			});
	}

	void Renderer::CopyTexture2DToTextureCube(const Texture2D* _srcTexture2D, const TextureCube* _dstCubemap, UInt32 _faceIndex, UInt32 _mipLevel)
	{
		EnqueueCommand([_dstCubemap, _faceIndex, _srcTexture2D, _mipLevel]()
			{
				TextureCopyRegion region = {};
				region.extent[0] = _srcTexture2D->GetWidth();
				region.extent[1] = _srcTexture2D->GetHeight();
				region.extent[2] = 1;

				region.srcSubresource.mipLevel = 0;
				region.srcSubresource.baseLayer = 0;
				region.srcSubresource.layerCount = 1;

				region.dstSubresource.mipLevel = _mipLevel;
				region.dstSubresource.baseLayer = _faceIndex;
				region.dstSubresource.layerCount = 1;

				renderContext->CopyTexture(_srcTexture2D->GetGPUTexture(), _dstCubemap->GetGPUTexture(), region);
			});
	}

	void Renderer::CopyTextureCubeToTexture2D(const TextureCube* _srcCubemap, const Texture2D* _dstTexture2D, UInt32 _faceIndex, UInt32 _mipLevel)
	{
		EnqueueCommand([_srcCubemap, _faceIndex, _dstTexture2D, _mipLevel]()
			{
				TextureCopyRegion region = {};
				region.extent[0] = _srcCubemap->GetWidth();
				region.extent[1] = _srcCubemap->GetHeight();
				region.extent[2] = 1;

				region.srcSubresource.mipLevel = _mipLevel;
				region.srcSubresource.baseLayer = _faceIndex;
				region.srcSubresource.layerCount = 1;

				region.dstSubresource.mipLevel = 0;
				region.dstSubresource.baseLayer = 0;
				region.dstSubresource.layerCount = 1;

				renderContext->CopyTexture(_srcCubemap->GetGPUTexture(), _dstTexture2D->GetGPUTexture(), region);
			});
	}

	void Renderer::TransitionTextureState(Texture* _texture, ResourceState _afterState, UInt32 _baseMip, UInt32 _mipLevels, UInt32 _baseLayer, UInt32 _layerCount)
	{
		EnqueueCommand([_texture, _afterState, _baseMip, _mipLevels, _baseLayer, _layerCount]()
			{
				if (_texture->GetGPUTexture()->GetState() == _afterState)
				{
					return;
				}
				renderContext->TransitionTextureState(_texture->GetGPUTexture(), _afterState, _baseMip, _mipLevels, _baseLayer, _layerCount);
			});
	}


	void Renderer::TransitionBufferState(Buffer* _buffer, ResourceState _afterState)
	{
		EnqueueCommand([_buffer, _afterState]()
			{
				if (_buffer->GetGPUBuffer()->GetState() == _afterState)
				{
					return;
				}
				renderContext->TransitionBufferState(_buffer->GetGPUBuffer(), _afterState);
			});
	}


	void Renderer::GenerateMips(Texture* _texture)
	{
		EnqueueCommand([_texture]()
			{
				renderContext->GenerateMips(_texture->GetGPUTexture());
			});
	}

	void Renderer::ExecutePreFrameCommands()
	{
		while (!singleTimeCommandQueue.IsEmpty())
		{
			// 실행 중에 같은 큐에 명령이 추가되면 큐 안의 명령이 옮겨질 수 있으므로 먼저 꺼낸다
			RenderCommand command = singleTimeCommandQueue.Dequeue();
			command();
		}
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
			renderThread->Submit(submittedQueue, [submittedQueueIndex]()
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
			//싱글 스레드일 경우 그냥 실행
			submittedQueue->Execute();
		}
		for (IResourcePool* pool : pools)
		{
			pool->FlushInFlight();
			pool->CleanUp(); // If not used for 100 frames, remove from pool
		}
		currentLoop += 1;
		DeletionQueue::SetRecordingFrame(currentLoop);
		for (IResourcePool* pool : pools)
		{
			pool->UpdatePoolState(currentLoop);
		}
	}
}
