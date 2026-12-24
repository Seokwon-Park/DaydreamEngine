#pragma once

namespace Reverie { class Context; }

namespace Daydream
{
	class UIPanel
	{
	public:
		virtual ~UIPanel() = default;

		virtual void OnGuiRender(Reverie::Context& _gui) {}
	protected:
	private:
	};
}