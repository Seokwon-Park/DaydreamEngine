#pragma once
#include "Daydream/Graphics/Core/RenderCommandList.h"

namespace Reverie { struct DrawData; }

namespace Daydream
{
	// ReverieGUI가 만든 그림을 그래픽 API로 그린다. RenderDevice가 자기 API에 맞는 것을 만든다.
	// 렌더 스레드에서 같은 그림과 같은 _target으로 Prepare와 Render를 짝지어 부른다. _target마다 한 프레임에 한 번이다.
	// _target은 그림을 낼 창의 번호다. 0은 메인 창이고, 새 글자의 그림이 여기에만 들어 있으므로 언제나 먼저 그린다.
	class GuiRenderer
	{
	public:
		virtual ~GuiRenderer() = default;

		// 렌더 타겟을 열기 전에 부른다. Vulkan은 렌더링 중에 텍스처를 복사할 수 없어 여기서 해 둔다
		virtual void Prepare(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) {}
		// 지금 열려 있는 렌더 타겟에 그린다
		virtual void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) = 0;
	};
}
