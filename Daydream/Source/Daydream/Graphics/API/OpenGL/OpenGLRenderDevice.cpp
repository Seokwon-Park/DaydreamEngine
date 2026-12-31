#include "DaydreamPCH.h"
#include "OpenGLShader.h"
#include "OpenGLBuffer.h"
#include "OpenGLTexture.h"
#include "OpenGLTextureView.h"
#include "OpenGLTextureCube.h"
#include "OpenGLSampler.h"
#include "OpenGLSwapchain.h"
#include "OpenGLRenderDevice.h"
#include "OpenGLRenderContext.h"
#include "OpenGLGraphicsPipelineState.h"
#include "OpenGLGuiRenderer.h"
#include "OpenGLUtility.h"

#include "glad/glad.h"
#include "Daydream/Core/Platform.h"
#include "Daydream/Core/Window.h"

namespace Daydream
{
	OpenGLRenderDevice::OpenGLRenderDevice()
	{
		API = RendererAPIType::OpenGL;
	}

	OpenGLRenderDevice::~OpenGLRenderDevice()
	{
		Platform::DestroyGLContext(sharedContext);
		Platform::DestroyGLContext(glContext);
	}
	bool OpenGLRenderDevice::Init()
	{
		// 아직 창을 모르므로 보이지 않는 창에 붙인다. 그릴 창은 OpenGLSwapchain이 붙인다
		glContext = Platform::CreateGLContext();
		if (glContext == nullptr)
		{
			return false; // 이유는 CreateGLContext가 로그에 남겼다
		}
		Platform::MakeGLContextCurrent(glContext);

		if (!gladLoadGLLoader(Platform::GetGLProcAddress))
		{
			DAYDREAM_CORE_ERROR("Failed to initialize Glad!");
			return false;
		}

		glEnable(GL_DEBUG_OUTPUT);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); // 에러 발생 즉시 콜백 

		glDebugMessageCallback([](GLenum source, GLenum type, GLuint id,
			GLenum severity, GLsizei length, const GLchar* message, const void* userParam)
			{
				if (type == GL_DEBUG_TYPE_ERROR)
				{
					static_cast<OpenGLRenderDevice*>(const_cast<void*>(userParam))->ReportFailure(DreamTL::Format("OpenGL error: {}", message));
					// 메모리가 모자란 것은 코드 잘못이 아니다. 만들던 쪽이 처리한다. 번호를 오류 코드로 주는 드라이버에서만 구별된다
					if (id != GL_OUT_OF_MEMORY) DAYDREAM_CORE_DEBUGBREAK("OpenGL error: {}", message);
				}
			}, this);

		glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
		//GLint count;
		//glGetIntegerv(GL_NUM_EXTENSIONS, &count);

		//for (GLint i = 0; i < count; ++i)
		//{
		//	const char* extension = (const char*)glGetStringi(GL_EXTENSIONS, i);
		//	if (!strcmp(extension, "GL_NVX_gpu_memory_info"))
		//		printf("%d: %s\n", i, extension);
		//}

		info.APIName = "OpenGL Info:";
		info.vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
		info.physicalDeviceInfo = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
		info.version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
		return true;
	}
	void OpenGLRenderDevice::Shutdown()
	{
	}

	bool OpenGLRenderDevice::SwitchToSharedContext()
	{
		Platform::GLContext* previousContext = Platform::GetCurrentGLContext();
		Platform::GLSurface* previousSurface = Platform::GetCurrentGLSurface();

		// 스레드에 붙어 있는 컨텍스트와는 공유하지 못할 수 있으므로 먼저 떼어 낸다
		Platform::MakeGLContextCurrent(nullptr);
		if (sharedContext == nullptr)
		{
			sharedContext = Platform::CreateGLContext(glContext);
			if (sharedContext == nullptr)
			{
				Platform::MakeGLContextCurrent(previousContext, previousSurface);
				return false;
			}
		}
		Platform::MakeGLContextCurrent(sharedContext);
		return true;
	}

	UniquePtr<RenderContext> OpenGLRenderDevice::CreateContext()
	{
		return MakeUnique<OpenGLRenderContext>(this);
	}

	SharedPtr<RenderCommandList> OpenGLRenderDevice::CreateRenderCommandList()
	{
		return MakeUnique<RenderCommandList>();
	}

	UniquePtr<GPUBuffer> OpenGLRenderDevice::CreateGPUBuffer(const BufferDesc& _desc)
	{
		GraphicsUtility::OpenGL::ClearErrors();
		UniquePtr<OpenGLGPUBuffer> result = MakeUnique<OpenGLGPUBuffer>(_desc);
		if (const GLenum error = glGetError(); error != GL_NO_ERROR)
		{
			ReportCreateFailure(_desc, GraphicsUtility::OpenGL::DescribeError(error));
			return nullptr;
		}
		return result;
	}

	UniquePtr<GPUTexture> OpenGLRenderDevice::CreateGPUTexture(const TextureDesc& _desc)
	{
		GraphicsUtility::OpenGL::ClearErrors();
		UniquePtr<OpenGLGPUTexture> result = MakeUnique<OpenGLGPUTexture>(_desc);
		if (const GLenum error = glGetError(); error != GL_NO_ERROR)
		{
			ReportCreateFailure(_desc, GraphicsUtility::OpenGL::DescribeError(error));
			return nullptr;
		}
		return result;
	}

	UniquePtr<TextureView> OpenGLRenderDevice::CreateTextureView(Texture* _texture, const TextureViewDesc& _desc)
	{
		OpenGLGPUTexture* texture = Cast<OpenGLGPUTexture*>(_texture->GetGPUTexture());
		GraphicsUtility::OpenGL::ClearErrors();
		UniquePtr<OpenGLTextureView> result = MakeUnique<OpenGLTextureView>(this, texture, _desc);
		if (const GLenum error = glGetError(); error != GL_NO_ERROR)
		{
			ReportCreateFailure(_desc, GraphicsUtility::OpenGL::DescribeError(error));
			return nullptr;
		}
		return result;
	}

	//SharedPtr<VertexBuffer> OpenGLRenderDevice::CreateDynamicVertexBuffer(UInt32 _size, UInt32 _stride, UInt32 _initialDataSize, const void* _initialData)
	//{
	//	BufferDesc desc{};
	//	desc.bufferUsage = BufferUsage::Vertex;
	//	desc.memoryUsage = MemoryUsage::Dynamic;
	//	desc.size = _size;
	//	desc.initialData = _initialData;

	//	SharedPtr<D3D11GPUBuffer> gpuBuffer = MakeShared<D3D11GPUBuffer>(this, desc);

	//	SharedPtr<VertexBuffer> vertexBuffer = MakeShared<VertexBuffer>(gpuBuffer, _stride);
	//	if (_initialData != nullptr)
	//	{
	//		vertexBuffer->UpdateData(_initialData, _initialDataSize);
	//	}
	//	return vertexBuffer;
	//}

	//SharedPtr<VertexBuffer> OpenGLRenderDevice::CreateStaticVertexBuffer(UInt32 _size, UInt32 _stride, const void* _initialData)
	//{
	//	return MakeShared<OpenGLVertexBuffer>(_size, _stride, _initialData);
	//}

	//SharedPtr<IndexBuffer> Daydream::OpenGLRenderDevice::CreateIndexBuffer(const UInt32* _indices, UInt32 _count)
	//{
	//	return MakeShared<OpenGLIndexBuffer>(_indices, _count);
	//}

	/*SharedPtr<ConstantBuffer> OpenGLRenderDevice::CreateConstantBuffer(UInt32 _size)
	{
		return MakeShared<OpenGLConstantBuffer>(_size);
	}*/

	//}

	UniquePtr<GraphicsPipelineState> OpenGLRenderDevice::CreatePipelineState(const GraphicsPipelineStateDesc& _desc)
	{
		return MakeUnique<OpenGLGraphicsPipelineState>(_desc);
	}

	SharedPtr<Shader> OpenGLRenderDevice::CreateShader(const ShaderType& _type)
	{
		return MakeShared<OpenGLShader>(_type);
	}


	UniquePtr<Swapchain> Daydream::OpenGLRenderDevice::CreateSwapchain(void* _osWindow, const SwapchainDesc& _desc)
	{
		UniquePtr<OpenGLSwapchain> swapchain = MakeUnique<OpenGLSwapchain>(this, _osWindow, _desc);
		if (!swapchain->IsValid())
		{
			return nullptr;
		}
		return swapchain;
	}

	/*SharedPtr<Texture2D> OpenGLRenderDevice::CreateEmptyTexture2D(const TextureDesc& _desc)
	{
		return MakeShared<OpenGLTexture2D>(_desc);
	}

	UniquePtr<Texture2D> OpenGLRenderDevice::CreateTexture2D(const void* _imageData, const TextureDesc& _desc)
	{
		return MakeShared<OpenGLTexture2D>(_desc, _imageData);
	}

	UniquePtr<TextureCube> OpenGLRenderDevice::CreateTextureCube(Array<const void*>& _imagePixels, const TextureDesc& _desc)
	{
		return MakeShared<OpenGLTextureCube>(_desc, _imagePixels);
	}

	UniquePtr<TextureCube> OpenGLRenderDevice::CreateTextureCube(const Array<UniquePtr<Texture2D>>& _textures, const TextureDesc& _desc)
	{
		Array<const void*> dummy;
		SharedPtr<OpenGLTextureCube> textureCube = MakeShared<OpenGLTextureCube>(_desc, dummy);

		for (int i = 0; i < 6; i++)
		{
			CopyTextureToCubemapFace(textureCube.get(), i, _textures[i].get(), 0);
		}

		return textureCube;
	}

	UniquePtr<TextureCube> OpenGLRenderDevice::CreateEmptyTextureCube(const TextureDesc& _desc)
	{
		Array<const void*> dummy;
		auto textureCube = MakeShared<OpenGLTextureCube>(_desc, dummy);

		return textureCube;
	}*/

	UniquePtr<Sampler> OpenGLRenderDevice::CreateSampler(const SamplerDesc& _desc)
	{
		return  MakeUnique<OpenGLSampler>(_desc);
	}

	UniquePtr<GuiRenderer> OpenGLRenderDevice::CreateGuiRenderer()
	{
		UniquePtr<OpenGLGuiRenderer> result = MakeUnique<OpenGLGuiRenderer>(this);
		if (!result->IsValid()) return nullptr;
		return result;
	}

	//void OpenGLRenderDevice::CopyTexture2D(SharedPtr<Texture2D> _src, SharedPtr<Texture2D> _dst)
	//{
	//	OpenGLTexture2D* src = static_cast<OpenGLTexture2D*>(_src.get());
	//	OpenGLTexture2D* dst = static_cast<OpenGLTexture2D*>(_dst.get());
	//	glCopyImageSubData(
	//		src->GetTextureID(),          // 원본 텍스처 이름
	//		GL_TEXTURE_2D,       // 원본 텍스처 타입
	//		0,                   // 원본 밉맵 레벨
	//		0, 0, 0,             // 원본 오프셋 (x, y, z)
	//		dst->GetTextureID(),          // 대상 텍스처 이름
	//		GL_TEXTURE_2D,       // 대상 텍스처 타입
	//		0,                   // 대상 밉맵 레벨
	//		0, 0, 0,             // 대상 오프셋 (x, y, z)
	//		_src->GetWidth(),               // 복사할 너비
	//		_src->GetHeight(),              // 복사할 높이
	//		1                    // 복사할 깊이 (2D 텍스처는 1)
	//	);
	//}

	//void OpenGLRenderDevice::CopyTextureToCubemapFace(TextureCube* _dstCubemap, UInt32 _faceIndex, Texture2D* _srcTexture2D, UInt32 _mipLevel)
	//{
	//	OpenGLTexture2D* src = static_cast<OpenGLTexture2D*>(_srcTexture2D);
	//	OpenGLTextureCube* dst = static_cast<OpenGLTextureCube*>(_dstCubemap);
	//	glCopyImageSubData(
	//		src->GetTextureID(),      // 원본 텍스처 핸들
	//		GL_TEXTURE_2D,        // 원본 타겟 타입
	//		0,                    // 원본 밉 레벨
	//		0, 0, 0,              // 원본 좌표 (x, y, z)
	//		dst->GetTextureID(),         // 대상 텍스처 핸들
	//		GL_TEXTURE_CUBE_MAP,  // 대상 타겟 타입
	//		_mipLevel,             // 대상 밉 레벨
	//		0, 0, _faceIndex,      // 대상 좌표 (x, y, layer) - faceIndex가 레이어를 지정!
	//		src->GetWidth(), src->GetHeight(), 1      // 복사할 크기
	//	);
	//}
}
