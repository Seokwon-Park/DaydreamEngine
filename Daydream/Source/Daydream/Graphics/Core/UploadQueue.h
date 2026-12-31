#pragma once

#include "Daydream/Enum/RendererEnums.h"

namespace Daydream
{
	class CommandRecorder;
	class GPUBuffer;
	class GPUTexture;
	class RenderDevice;
	class UploadBufferPool;

	// 버퍼와 텍스처에 처음 넣을 데이터를 모아 둔다. 실제 복사는 RecordPending이 명령으로 적는다.
	// 메인 스레드에서만 부른다
	class UploadQueue
	{
	public:
		explicit UploadQueue(RenderDevice& _device);
		~UploadQueue();

		// 데이터는 바로 복사해 두므로 부른 뒤에 지워도 된다. 복사해 둘 버퍼를 만들지 못하면 아무것도 하지 않고 false
		bool UploadToBuffer(GPUBuffer& _buffer, const void* _data, UInt32 _size, ResourceState _finalState);
		bool UploadToTexture(GPUTexture& _texture, const void* _pixels); // 가장 큰 밉 하나. 줄 사이에 빈 곳이 없는 픽셀을 받는다

		// 모아 둔 것을 모두 올린다. 그것을 쓰는 그리기보다 먼저, BeginRendering과 EndRendering 사이가 아닐 때 부른다
		void RecordPending(CommandRecorder& _recorder);

		// 한 번 쓴 업로드 버퍼를 몇 프레임 뒤에 다시 쓸지
		void SetReuseDelay(UInt32 _frames);
		void SetRecordingFrame(UInt32 _frame);

		void Clear();
	private:
		// 무엇을 어디로 복사할지. buffer와 texture 중 하나만 있다
		struct Upload
		{
			const GPUBuffer* source = nullptr;
			GPUBuffer* buffer = nullptr;
			GPUTexture* texture = nullptr;
			UInt32 size = 0;
			ResourceState finalState = ResourceState::Undefined; // 복사한 뒤의 상태
		};

		// 버퍼를 만들지 못하면 nullptr
		const GPUBuffer* CopyToUploadBuffer(const void* _data, UInt32 _size);

		RenderDevice& device;
		UniquePtr<UploadBufferPool> bufferPool;
		Array<Upload> pending;
	};
}
