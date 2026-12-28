#include "DaydreamPCH.h"
#include "RenderCommandQueue.h"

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
			command(_context);
		}
	}
}

