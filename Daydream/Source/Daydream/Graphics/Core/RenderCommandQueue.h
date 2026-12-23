#pragma once

namespace Daydream
{
	using RenderCommand = UniqueFunction<void()>;

	class RenderCommandQueue
	{
	public:
		RenderCommandQueue() {};
		~RenderCommandQueue() = default;

		void AddRenderCommand(RenderCommand _command);
		void Execute();
	protected:

	private:
		Queue<RenderCommand> renderCommandQueue;
	};
}
