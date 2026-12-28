#include "DaydreamPCH.h"
#include "RenderGraphPanel.h"

#include <array>
#include <cmath>

namespace Daydream
{
	namespace
	{
		using Reverie::Rect;
		using Reverie::Vec2;

		constexpr float NodePadding = 8.0f;
		constexpr float PinRadius = 4.0f;
		constexpr float PinSpace = 14.0f;       // 노드의 테두리에서 핀의 이름까지
		constexpr float InputGap = 24.0f;       // 입력의 이름과 출력의 이름 사이
		constexpr float ColumnGap = 90.0f;
		constexpr float NodeGap = 24.0f;
		constexpr float CanvasMargin = 20.0f;

		std::string GetFormatName(RenderFormat _format)
		{
			switch (_format)
			{
			case RenderFormat::R32G32B32A32_FLOAT: return "R32G32B32A32_FLOAT";
			case RenderFormat::R16G16B16A16_FLOAT: return "R16G16B16A16_FLOAT";
			case RenderFormat::R16G16_FLOAT:       return "R16G16_FLOAT";
			case RenderFormat::R11G11B10_FLOAT:    return "R11G11B10_FLOAT";
			case RenderFormat::R8G8B8A8_UNORM:     return "R8G8B8A8_UNORM";
			case RenderFormat::R8G8B8A8_UNORM_SRGB: return "R8G8B8A8_UNORM_SRGB";
			case RenderFormat::R32_TYPELESS:       return "R32_TYPELESS";
			case RenderFormat::R32_FLOAT:          return "R32_FLOAT";
			case RenderFormat::R32_SINT:           return "R32_SINT";
			case RenderFormat::D32_FLOAT:          return "D32_FLOAT";
			case RenderFormat::R24G8_TYPELESS:     return "R24G8_TYPELESS";
			case RenderFormat::D24_UNORM_S8_UINT:  return "D24_UNORM_S8_UINT";
			default:                               return "Format " + std::to_string(static_cast<int>(_format));
			}
		}

		Reverie::Color GetPinColor(const Reverie::Theme& _theme, bool _isDepth)
		{
			return _isDepth ? Reverie::Color::FromBytes(222, 184, 92) : _theme.accent;
		}

		Reverie::Color Fade(Reverie::Color _color)
		{
			return Reverie::Color::FromBytes(_color.R(), _color.G(), _color.B(), static_cast<std::uint8_t>(_color.A() / 5));
		}

		Rect Offset(const Rect& _rect, Vec2 _offset)
		{
			return { _rect.x + _offset.x, _rect.y + _offset.y, _rect.w, _rect.h };
		}

		// 핀의 동그라미는 노드의 테두리 위에 걸친다
		Vec2 GetPinCenter(const Rect& _node, const Rect& _row, bool _isInput)
		{
			return { _isInput ? _node.x : _node.Right(), _row.y + _row.h * 0.5f };
		}
	}

	void RenderGraphPanel::OnGuiRender(Reverie::Context& _gui)
	{
		if (!isOpen) return;

		const Reverie::WindowScope window(_gui, "Render Graph", { .rect = { 160.0f, 140.0f, 960.0f, 400.0f }, .minSize = { 240.0f, 160.0f }, .open = &isOpen });
		Reverie::Font* font = _gui.GetDefaultFont();
		if (!window || font == nullptr) return;

		{
			const Reverie::BoxScope bar(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap, .alignY = Reverie::Align::Center });
			if (Reverie::Button(_gui, "Arrange"))
			{
				movedNodes.Clear();
				scroll = {};
			}
			Reverie::Tooltip(_gui, "Put every node back in its place.");
			const std::string counts = std::to_string(renderGraph.GetRenderPasses().Size()) + " passes, " + std::to_string(renderGraph.GetResourceNodes().Size()) + " textures";
			Reverie::Text(_gui, counts, _gui.GetTheme().textDim);
			if (renderGraph.GetExecutionOrder().IsEmpty() && !renderGraph.GetRenderPasses().IsEmpty())
			{
				Reverie::Text(_gui, "Not running. The console shows why.", Reverie::Color::FromBytes(232, 108, 98));
			}
		}

		BuildNodes();
		BuildLinks();
		Arrange(_gui.GetTheme(), *font);

		const Reverie::WidgetId canvas = _gui.GetId("Canvas");
		HandleMouse(_gui, canvas);

		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::BoxScope box(_gui,
			{
				.width = Reverie::Size::Grow(),
				.height = Reverie::Size::Grow(),
				.style = { .background = theme.background, .border = theme.border, .rounding = theme.rounding },
			}, canvas);
		_gui.SetBoxDrawing([this, theme, font](Reverie::DrawList& _draw, const Rect& _rect) { Draw(_draw, _rect, theme, *font); });
	}

	void RenderGraphPanel::BuildNodes()
	{
		nodes.Clear();

		const Array<RenderGraphPass>& passes = renderGraph.GetRenderPasses();
		const Array<ResourceNode>& resources = renderGraph.GetResourceNodes();
		const Array<UInt32>& order = renderGraph.GetExecutionOrder();

		Array<bool> isDepth(resources.Size(), false);
		for (const RenderGraphPass& pass : passes)
		{
			if (pass.GetDepthWrite().resource != UINT32_MAX) isDepth[pass.GetDepthWrite().resource] = true;
		}

		// 실행하지 못한 그래프는 추가한 순서로라도 보여 준다. 무엇이 잘못 이어졌는지 찾을 수 있다
		for (UInt32 i = 0; i < passes.Size(); i++)
		{
			Node node{};
			node.pass = order.IsEmpty() ? i : order[i];

			const RenderGraphPass& pass = passes[node.pass];
			node.title = std::to_string(i + 1) + ". " + std::string(ToStdView(pass.GetName()));

			const RenderGraphDrawList& drawList = pass.GetDesc().drawList;
			const bool drawsMeshes = pass.GetPipeline()->GetPipelineType() == PipelineType::Geometry || !drawList.IsEmpty();
			node.detail = drawsMeshes ? "Meshes: " + std::to_string(drawList.end() - drawList.begin()) : "Full screen";

			auto addPin = [&](UInt32 _resource, bool _isInput)
				{
					if (_resource == UINT32_MAX) return;   // 셰이더의 출력에 아무것도 잇지 않았다
					node.pins.Add({ .resource = _resource, .isInput = _isInput, .isDepth = isDepth[_resource], .name = ToStdView(resources[_resource].name) });
				};
			// Load는 앞에서 그린 것 위에 이어 그리므로 입력이기도 하다
			auto addWrite = [&](const RenderGraphWrite& _write)
				{
					if (_write.loadOp == AttachmentLoadOp::Load) addPin(_write.resource, true);
					addPin(_write.resource, false);
				};

			for (const RenderGraphRead& read : pass.GetReads()) addPin(read.resource, true);
			for (const RenderGraphWrite& write : pass.GetColorWrites()) addWrite(write);
			addWrite(pass.GetDepthWrite());
			nodes.Add(Move(node));
		}
	}

	void RenderGraphPanel::BuildLinks()
	{
		links.Clear();

		// 실행 순서로 훑으면서 텍스처마다 마지막으로 쓴 핀을 기억한다
		struct Writer
		{
			UInt32 node = UINT32_MAX;
			UInt32 pin = 0;
		};
		Array<Writer> writers(renderGraph.GetResourceNodes().Size());

		for (UInt32 n = 0; n < nodes.Size(); n++)
		{
			Node& node = nodes[n];
			for (UInt32 p = 0; p < node.pins.Size(); p++)
			{
				Pin& pin = node.pins[p];
				if (!pin.isInput) continue;

				const Writer& writer = writers[pin.resource];
				if (writer.node == UINT32_MAX) continue;

				links.Add({ writer.node, writer.pin, n, p });
				pin.isLinked = true;
				nodes[writer.node].pins[writer.pin].isLinked = true;
				node.column = Math::Max(node.column, nodes[writer.node].column + 1);
			}
			for (UInt32 p = 0; p < node.pins.Size(); p++)
			{
				if (!node.pins[p].isInput) writers[node.pins[p].resource] = { n, p };
			}
		}
	}

	void RenderGraphPanel::Arrange(const Reverie::Theme& _theme, Reverie::Font& _font)
	{
		const float rowHeight = _font.GetHeight() + _theme.paddingY * 2.0f;
		const float headerHeight = rowHeight + _font.GetHeight() + _theme.paddingY;   // 이름과 설명 두 줄

		UInt32 columnCount = 0;
		for (Node& node : nodes)
		{
			float inputWidth = 0.0f;
			float outputWidth = 0.0f;
			UInt32 inputCount = 0;
			UInt32 outputCount = 0;
			for (Pin& pin : node.pins)
			{
				float& width = pin.isInput ? inputWidth : outputWidth;
				UInt32& count = pin.isInput ? inputCount : outputCount;
				pin.row.w = _font.MeasureText(pin.name).x + PinSpace;
				pin.row.h = rowHeight;
				pin.row.y = headerHeight + NodePadding * 0.5f + rowHeight * count;
				width = Math::Max(width, pin.row.w);
				count++;
			}

			const float textWidth = Math::Max(_font.MeasureText(node.title).x, _font.MeasureText(node.detail).x) + NodePadding * 2.0f;
			node.rect.w = std::ceil(Math::Max(textWidth, inputWidth + outputWidth + InputGap));
			node.rect.h = std::ceil(headerHeight + NodePadding + rowHeight * Math::Max(inputCount, outputCount));
			for (Pin& pin : node.pins)
			{
				pin.row.x = pin.isInput ? 0.0f : node.rect.w - pin.row.w;
			}
			columnCount = Math::Max(columnCount, node.column + 1);
		}

		float x = CanvasMargin;
		for (UInt32 column = 0; column < columnCount; column++)
		{
			float y = CanvasMargin;
			float width = 0.0f;
			for (Node& node : nodes)
			{
				if (node.column != column) continue;
				node.rect.x = x;
				node.rect.y = y;
				y += node.rect.h + NodeGap;
				width = Math::Max(width, node.rect.w);
			}
			x += width + ColumnGap;
		}

		for (Node& node : nodes)
		{
			if (const auto moved = movedNodes.Find(renderGraph.GetRenderPasses()[node.pass].GetName()); moved != movedNodes.end())
			{
				node.rect.x = moved->GetValue().x;
				node.rect.y = moved->GetValue().y;
			}
			for (Pin& pin : node.pins) pin.row = Offset(pin.row, { node.rect.x, node.rect.y });
		}
	}

	void RenderGraphPanel::HandleMouse(Reverie::Context& _gui, Reverie::WidgetId _canvas)
	{
		hoveredNode = UINT32_MAX;
		hoveredResource = UINT32_MAX;

		const Reverie::LayoutRect canvas = _gui.GetLayoutRect(_canvas).value_or(Reverie::LayoutRect{});
		const Vec2 drag = _gui.GetInput().dragDelta;

		// 나중에 부른 것이 위에 있다. 빈 곳, 노드, 핀의 순서다
		// 놓는 프레임에 움직인 것도 더하려고 held 대신 GetActiveId를 본다
		(void)_gui.ButtonBehavior(_canvas);
		if (_gui.GetActiveId() == _canvas)
		{
			scroll.x += drag.x;
			scroll.y += drag.y;
		}

		const Vec2 origin = { canvas.rect.x + scroll.x, canvas.rect.y + scroll.y };
		_gui.PushId("Nodes");
		for (UInt32 n = 0; n < nodes.Size(); n++)
		{
			Node& node = nodes[n];
			const Reverie::WidgetId nodeId = _gui.GetId(n);
			const bool isNodeHovered = _gui.ButtonBehavior(nodeId, Offset(node.rect, origin).Intersect(canvas.visible)).hovered;
			bool isDragged = _gui.GetActiveId() == nodeId;
			if (isNodeHovered || isDragged) hoveredNode = n;

			_gui.PushId(n);
			for (UInt32 p = 0; p < node.pins.Size(); p++)
			{
				const Pin& pin = node.pins[p];
				Rect row = Offset(pin.row, origin);
				row.x -= pin.isInput ? PinRadius : 0.0f;   // 테두리 밖으로 나온 동그라미
				row.w += PinRadius;

				const Reverie::WidgetId pinId = _gui.GetId(p);
				if (_gui.ButtonBehavior(pinId, row.Intersect(canvas.visible)).hovered)
				{
					hoveredResource = pin.resource;
					Reverie::Tooltip(_gui, DescribeResource(pin.resource));
				}
				isDragged |= _gui.GetActiveId() == pinId;
			}
			_gui.PopId();

			if (isDragged && (drag.x != 0.0f || drag.y != 0.0f))
			{
				node.rect = Offset(node.rect, drag);
				for (Pin& pin : node.pins) pin.row = Offset(pin.row, drag);
				movedNodes.AddOrAssign(renderGraph.GetRenderPasses()[node.pass].GetName(), Vec2{ node.rect.x, node.rect.y });
			}
		}
		_gui.PopId();
	}

	std::string RenderGraphPanel::DescribeResource(UInt32 _resource) const
	{
		const ResourceNode& resource = renderGraph.GetResourceNodes()[_resource];
		const Array<RenderGraphPass>& passes = renderGraph.GetRenderPasses();
		const auto getSize = [](UInt32 _width, UInt32 _height) { return std::to_string(_width) + " x " + std::to_string(_height); };

		std::string text(ToStdView(resource.name));
		text += "\n" + GetFormatName(resource.format) + ", " + getSize(resource.width, resource.height);
		if (resource.drawWidth != resource.width || resource.drawHeight != resource.height)
		{
			text += " (draws " + getSize(resource.drawWidth, resource.drawHeight) + ")";
		}
		text += resource.isExternal ? "\nKept outside the graph" : "\nTaken from the texture pool";
		if (resource.firstPass != UINT32_MAX)
		{
			text += "\nUsed from " + std::string(ToStdView(passes[resource.firstPass].GetName())) + " to " + std::string(ToStdView(passes[resource.lastPass].GetName()));
		}
		return text;
	}

	void RenderGraphPanel::Draw(Reverie::DrawList& _draw, const Rect& _canvas, const Reverie::Theme& _theme, Reverie::Font& _font) const
	{
		const Vec2 origin = { _canvas.x + scroll.x, _canvas.y + scroll.y };
		_draw.PushClipRect({ _canvas.x + 1.0f, _canvas.y + 1.0f, _canvas.w - 2.0f, _canvas.h - 2.0f });
		for (const Link& link : links) DrawLink(_draw, link, origin, _theme);
		for (UInt32 n = 0; n < nodes.Size(); n++) DrawNode(_draw, n, origin, _theme, _font);
		_draw.PopClipRect();
	}

	void RenderGraphPanel::DrawLink(Reverie::DrawList& _draw, const Link& _link, Vec2 _origin, const Reverie::Theme& _theme) const
	{
		const Pin& fromPin = nodes[_link.fromNode].pins[_link.fromPin];
		const Pin& toPin = nodes[_link.toNode].pins[_link.toPin];
		const Vec2 from = GetPinCenter(Offset(nodes[_link.fromNode].rect, _origin), Offset(fromPin.row, _origin), false);
		const Vec2 to = GetPinCenter(Offset(nodes[_link.toNode].rect, _origin), Offset(toPin.row, _origin), true);

		// 양쪽 끝에서 가로로 나가는 3차 베지어 곡선
		const float bend = Math::Max(40.0f, std::abs(to.x - from.x) * 0.5f);
		std::array<Vec2, 25> points;
		for (std::size_t i = 0; i < points.size(); i++)
		{
			const float t = static_cast<float>(i) / static_cast<float>(points.size() - 1);
			const float s = 1.0f - t;
			const float a = s * s * s;
			const float b = 3.0f * s * s * t;
			const float c = 3.0f * s * t * t;
			const float d = t * t * t;
			points[i] = { a * from.x + b * (from.x + bend) + c * (to.x - bend) + d * to.x, (a + b) * from.y + (c + d) * to.y };
		}

		// 마우스를 올린 텍스처나 노드에 이어진 선만 남기고 흐리게 한다
		const bool isHovering = hoveredResource != UINT32_MAX || hoveredNode != UINT32_MAX;
		const bool isRelated = hoveredResource != UINT32_MAX ? fromPin.resource == hoveredResource : _link.fromNode == hoveredNode || _link.toNode == hoveredNode;
		const Reverie::Color color = GetPinColor(_theme, fromPin.isDepth);
		_draw.AddPolyline(points, isHovering && !isRelated ? Fade(color) : color, 2.0f);
	}

	void RenderGraphPanel::DrawNode(Reverie::DrawList& _draw, UInt32 _node, Vec2 _origin, const Reverie::Theme& _theme, Reverie::Font& _font) const
	{
		const Node& node = nodes[_node];
		const Rect rect = Offset(node.rect, _origin);
		const float headerHeight = _font.GetHeight() * 2.0f + _theme.paddingY * 3.0f;
		_draw.AddRectFilled(rect, _theme.panel, _theme.rounding);
		_draw.AddRectFilled({ rect.x, rect.y, rect.w, headerHeight }, _theme.titleBar, _theme.rounding);
		_draw.AddRect(rect, _node == hoveredNode ? _theme.accent : _theme.border, _theme.rounding);
		_draw.AddText(_font, { rect.x + NodePadding, rect.y + _theme.paddingY }, _theme.text, node.title);
		_draw.AddText(_font, { rect.x + NodePadding, rect.y + _theme.paddingY * 2.0f + _font.GetHeight() }, _theme.textDim, node.detail);

		for (const Pin& pin : node.pins)
		{
			const Rect row = Offset(pin.row, _origin);
			const Vec2 center = GetPinCenter(rect, row, pin.isInput);
			const Rect circle = { center.x - PinRadius, center.y - PinRadius, PinRadius * 2.0f, PinRadius * 2.0f };
			const Reverie::Color color = GetPinColor(_theme, pin.isDepth);

			// 이어진 곳이 없으면 속을 비운다
			_draw.AddRectFilled(circle, pin.isLinked ? color : _theme.background, PinRadius);
			_draw.AddRect(circle, color, PinRadius);

			const Reverie::Color textColor = pin.resource == hoveredResource ? _theme.text : _theme.textDim;
			_draw.AddText(_font, { pin.isInput ? row.x + PinSpace : row.x, row.y + _theme.paddingY }, textColor, pin.name);
		}
	}
}
