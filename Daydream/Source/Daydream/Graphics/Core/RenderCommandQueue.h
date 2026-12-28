#pragma once

namespace Daydream
{
	class RenderContext;
	using RenderCommand = UniqueFunction<void(RenderContext&)>;

	class RenderCommandQueue
	{
	public:
		RenderCommandQueue() {};
		~RenderCommandQueue() = default;

		void AddRenderCommand(RenderCommand&& _command);
		void Execute(RenderContext& _context);
	protected:

	private:
		Queue<RenderCommand> renderCommandQueue;
	};
}
