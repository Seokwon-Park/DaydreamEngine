#pragma once

namespace Daydream
{
	class RenderContext;
	class RenderDevice;
	using RenderCommand = UniqueFunction<void(RenderContext&)>;

	class RenderCommandQueue
	{
	public:
		explicit RenderCommandQueue(RenderDevice& _device) : device(_device) {}
		~RenderCommandQueue() = default;

		void AddRenderCommand(RenderCommand&& _command);
		void Execute(RenderContext& _context);   // 장치가 멈췄으면 남은 명령을 버리기만 한다
	protected:

	private:
		RenderDevice& device;
		Queue<RenderCommand> renderCommandQueue;
	};
}
