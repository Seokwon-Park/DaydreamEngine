#include "DaydreamPCH.h"
#include "FrameResources.h"

namespace Daydream
{
	FrameResources::FrameResources(RenderDevice& _device)
		: textures(_device), constantBuffers(_device), structuredBuffers(_device)
	{
		// 렌더 타깃은 GPU만 쓰므로 기다리지 않는다. 같은 프레임의 뒤 패스도 바로 다시 쓴다
		textures.Setup(0, 100);
	}

	void FrameResources::SetRecordingFrame(UInt32 _frame)
	{
		for (IResourcePool* pool : { static_cast<IResourcePool*>(&textures), static_cast<IResourcePool*>(&constantBuffers), static_cast<IResourcePool*>(&structuredBuffers) })
		{
			pool->FlushInFlight();
			pool->CleanUp(); // If not used for 100 frames, remove from pool
			pool->UpdatePoolState(_frame);
		}
	}
}
