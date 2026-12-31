#include "DaydreamPCH.h"
#include "RenderCommandQueue.h"

#include "RenderDevice.h"

namespace Daydream
{
	void RenderCommandQueue::AddRenderCommand(RenderCommand&& _command)
	{
		renderCommandQueue.Enqueue(Move(_command));
	}

	void RenderCommandQueue::Execute(RenderContext& _context)
	{
		while(!renderCommandQueue.IsEmpty())
		{
			// 실행 중에 같은 큐에 명령이 추가되면 큐 안의 명령이 옮겨질 수 있으므로 먼저 꺼낸다
			RenderCommand command = renderCommandQueue.Dequeue();
			if (device.IsLost()) continue;

			// vulkan.hpp는 GPU가 멈춘 것을 예외로 알려 준다
			try
			{
				command(_context);
			}
			catch (const std::exception& _exception)
			{
				device.ReportLost(_exception.what());
			}
		}
	}
}

