#pragma once

#include <string>

#include "Daydream.h"
#include "UIPanel.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	// 이번 프레임에 실행한 렌더 그래프를 보여 준다. 패스가 노드이고, 텍스처가 노드의 핀과 그 사이의 선이다
	class RenderGraphPanel : public UIPanel
	{
	public:
		explicit RenderGraphPanel(const RenderGraph& _renderGraph) : renderGraph(_renderGraph) {}

		void OnGuiRender(Reverie::Context& _gui) override;

		bool IsOpen() const { return isOpen; }
		void SetOpen(bool _open) { isOpen = _open; }
	private:
		// 위치는 모두 그래프 좌표다. 패널에서의 자리는 여기에 scroll과 캔버스의 왼쪽 위를 더한 것이다
		struct Pin
		{
			UInt32 resource;
			bool isInput;
			bool isDepth;
			bool isLinked = false;
			Reverie::Rect row;   // 핀과 이름
			std::string_view name;   // 이번 프레임에만 유효하다
		};

		struct Node
		{
			UInt32 pass;
			UInt32 column = 0;   // 앞서 끝나야 하는 패스들보다 오른쪽에 온다
			Reverie::Rect rect;
			std::string title;
			std::string detail;
			Array<Pin> pins;
		};

		struct Link
		{
			UInt32 fromNode;
			UInt32 fromPin;
			UInt32 toNode;
			UInt32 toPin;
		};

		void BuildNodes();
		void BuildLinks();
		void Arrange(const Reverie::Theme& _theme, Reverie::Font& _font);
		void HandleMouse(Reverie::Context& _gui, Reverie::WidgetId _canvas);
		std::string DescribeResource(UInt32 _resource) const;

		void Draw(Reverie::DrawList& _draw, const Reverie::Rect& _canvas, const Reverie::Theme& _theme, Reverie::Font& _font) const;
		void DrawLink(Reverie::DrawList& _draw, const Link& _link, Reverie::Vec2 _origin, const Reverie::Theme& _theme) const;
		void DrawNode(Reverie::DrawList& _draw, UInt32 _node, Reverie::Vec2 _origin, const Reverie::Theme& _theme, Reverie::Font& _font) const;

		const RenderGraph& renderGraph;   // 매 프레임 다시 만들어지므로 여기서 받은 것을 다음 프레임까지 들고 있지 않는다
		bool isOpen = false;

		// 매 프레임 다시 만든다
		Array<Node> nodes;   // 실행 순서
		Array<Link> links;
		UInt32 hoveredNode = UINT32_MAX;
		UInt32 hoveredResource = UINT32_MAX;

		Reverie::Vec2 scroll;
		HashMap<String, Reverie::Vec2> movedNodes;   // 사용자가 옮긴 노드의 위치. 패스의 이름으로 찾는다
	};
}
