#pragma once

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "UI/ImGuiWidgets.h"

namespace Reverie { class Context; }

namespace Daydream
{
	class UIPanel
	{
	public:
		virtual ~UIPanel() = default;

		// 아직 옮기지 않은 패널은 OnImGuiRender를, ReverieGUI로 옮긴 패널은 OnGuiRender를 만든다
		virtual void OnImGuiRender() {}
		virtual void OnGuiRender(Reverie::Context& _gui) {}
	protected:
	private:
	};
}