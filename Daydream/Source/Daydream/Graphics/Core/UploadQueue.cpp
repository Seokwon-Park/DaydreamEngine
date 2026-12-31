#include "DaydreamPCH.h"
#include "UploadQueue.h"

#include "Daydream/Graphics/Core/CommandRecorder.h"
#include "Daydream/Graphics/Core/RenderContext.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Pools/BufferPool/UploadBufferPool.h"
#include "Daydream/Graphics/Resources/Texture/Texture.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

namespace Daydream
{
	namespace
	{
		void Transition(RenderContext& _context, GPUBuffer* _buffer, ResourceState _state)
		{
			if (_buffer->GetState() != _state)
			{
				_context.TransitionBufferState(_buffer, _state);
			}
		}

		void Transition(RenderContext& _context, GPUTexture* _texture, ResourceState _state)
		{
			if (_texture->GetState() != _state)
			{
				_context.TransitionTextureState(_texture, _state, 0, 1);
			}
		}
	}

	UploadQueue::UploadQueue(RenderDevice& _device)
		: device(_device), bufferPool(MakeUnique<UploadBufferPool>(_device))
	{
	}

	UploadQueue::~UploadQueue() = default;

	bool UploadQueue::UploadToBuffer(GPUBuffer& _buffer, const void* _data, UInt32 _size, ResourceState _finalState)
	{
		const GPUBuffer* source = CopyToUploadBuffer(_data, _size);
		if (source == nullptr) return false;
		pending.Add({ .source = source, .buffer = &_buffer, .size = _size, .finalState = _finalState });
		return true;
	}

	bool UploadQueue::UploadToTexture(GPUTexture& _texture, const void* _pixels)
	{
		// API마다 한 줄의 크기를 맞춰야 하는 단위가 다르다
		const UInt32 height = _texture.GetHeight();
		const UInt32 rowSize = _texture.GetWidth() * GraphicsUtility::GetRenderFormatSize(_texture.GetFormat());
		const UInt32 alignedRowSize = device.GetAlignedRowPitch(_texture.GetWidth(), _texture.GetFormat());

		Array<UInt8> alignedPixels;
		alignedPixels.Resize(alignedRowSize * height);
		for (UInt32 row = 0; row < height; row++)
		{
			memcpy(alignedPixels.Data() + row * alignedRowSize, static_cast<const UInt8*>(_pixels) + row * rowSize, rowSize);
		}

		const UInt32 size = static_cast<UInt32>(alignedPixels.Size());
		const GPUBuffer* source = CopyToUploadBuffer(alignedPixels.Data(), size);
		if (source == nullptr) return false;
		pending.Add({ .source = source, .texture = &_texture, .size = size, .finalState = ResourceState::ShaderResource });
		return true;
	}

	void UploadQueue::RecordPending(CommandRecorder& _recorder)
	{
		if (pending.IsEmpty()) return;

		Array<Upload> uploads;
		uploads.Swap(pending);
		_recorder.Record([uploads = Move(uploads)](RenderContext& _context)
			{
				for (const Upload& upload : uploads)
				{
					if (upload.buffer != nullptr)
					{
						Transition(_context, upload.buffer, ResourceState::CopyDest);
						_context.CopyBuffer(upload.source, upload.buffer, upload.size);
						Transition(_context, upload.buffer, upload.finalState);
					}
					else
					{
						Transition(_context, upload.texture, ResourceState::CopyDest);
						_context.CopyBufferToTexture(upload.source, upload.texture);
						Transition(_context, upload.texture, upload.finalState);
					}
				}
			});
	}

	void UploadQueue::SetReuseDelay(UInt32 _frames)
	{
		bufferPool->Setup(_frames, 100);
	}

	void UploadQueue::SetRecordingFrame(UInt32 _frame)
	{
		bufferPool->FlushInFlight();
		bufferPool->CleanUp();
		bufferPool->UpdatePoolState(_frame);
	}

	void UploadQueue::Clear()
	{
		pending.Clear();
		bufferPool = MakeUnique<UploadBufferPool>(device);
	}

	const GPUBuffer* UploadQueue::CopyToUploadBuffer(const void* _data, UInt32 _size)
	{
		UniquePtr<UploadBuffer> uploadBuffer = bufferPool->RequestBuffer(_size);
		if (uploadBuffer == nullptr) return nullptr;
		uploadBuffer->UpdateData(_data, _size);

		// 바로 돌려줘도 GPU가 다 읽을 때까지 풀이 다시 내주지 않는다. 받는 쪽이 먼저 버려져도 DeletionQueue가 살려 둔다
		const GPUBuffer* source = uploadBuffer->GetGPUBuffer();
		bufferPool->ReturnResource(_size, Move(uploadBuffer));
		return source;
	}
}
