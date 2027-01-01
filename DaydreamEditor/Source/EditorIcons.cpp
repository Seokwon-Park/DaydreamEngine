#include "EditorIcons.h"

#include <cmath>
#include <initializer_list>
#include <numbers>
#include <vector>

namespace Daydream
{
	namespace
	{
		using Reverie::Vec2;

		constexpr Float32 GridSize = 16.0f;
		constexpr Float32 FillOpacity = 0.14f;   // 닫힌 면을 옅게 채워서 어두운 배경에서도 덩어리로 보이게 한다
		constexpr int CornerSegments = 6;
		constexpr int CircleSegments = 40;

		// 격자 좌표로 받아 화면에 그린다. 선의 가운데가 .5에 있어야 16px에서 픽셀 하나를 꽉 채운다
		class IconPainter
		{
		public:
			IconPainter(Reverie::DrawList& _draw, const Reverie::Rect& _rect, Reverie::Color _color)
				: draw(_draw)
				, origin(_draw.GetPixelGrid().SnapDown(_rect.x), _draw.GetPixelGrid().SnapDown(_rect.y))
				, unit(_rect.w / GridSize)
				, color(_color)
				, fillColor(Reverie::Color::FromBytes(_color.R(), _color.G(), _color.B(), static_cast<UInt8>(static_cast<Float32>(_color.A()) * FillOpacity)))
			{
			}

			void Line(std::initializer_list<Vec2> _points)
			{
				points.clear();
				for (const Vec2& point : _points) points.push_back(ToScreen(point));
				draw.AddPolyline(points, color, unit);
			}

			// 모서리를 _radius만큼 둥글린 다각형
			void Shape(std::initializer_list<Vec2> _corners, Float32 _radius)
			{
				BuildRounded(_corners, _radius);
				draw.AddPolyline(points, color, unit, true);
			}

			void Fill(std::initializer_list<Vec2> _corners, Float32 _radius)   // 볼록해야 한다
			{
				BuildRounded(_corners, _radius);
				draw.AddConvexFilled(points, fillColor);
			}

			void Circle(Vec2 _center, Float32 _radius, bool _filled)
			{
				BuildArc(_center, _radius, 0.0f, 360.0f, CircleSegments);
				points.pop_back();   // 첫 점과 같은 자리다
				if (_filled) draw.AddConvexFilled(points, fillColor);
				draw.AddPolyline(points, color, unit, true);
			}

			void Arc(Vec2 _center, Float32 _radius, Float32 _fromDegrees, Float32 _toDegrees)
			{
				BuildArc(_center, _radius, _fromDegrees, _toDegrees, CornerSegments * 2);
				draw.AddPolyline(points, color, unit);
			}

		private:
			Vec2 ToScreen(Vec2 _point) const { return origin + _point * unit; }

			void BuildArc(Vec2 _center, Float32 _radius, Float32 _fromDegrees, Float32 _toDegrees, int _segments)
			{
				points.clear();
				for (int i = 0; i <= _segments; i++)
				{
					const Float32 degrees = _fromDegrees + (_toDegrees - _fromDegrees) * static_cast<Float32>(i) / static_cast<Float32>(_segments);
					const Float32 angle = degrees * std::numbers::pi_v<Float32> / 180.0f;
					points.push_back(ToScreen(_center + Vec2(std::cos(angle), std::sin(angle)) * _radius));
				}
			}

			void BuildRounded(std::initializer_list<Vec2> _corners, Float32 _radius)
			{
				points.clear();
				const Vec2* corners = _corners.begin();
				const size_t count = _corners.size();
				for (size_t i = 0; i < count; i++)
				{
					// 양쪽 변에서 _radius만큼 떨어진 두 점을 꼭짓점 쪽으로 휜 곡선으로 잇는다
					const Vec2 corner = corners[i];
					const Vec2 from = corner + (corners[(i + count - 1) % count] - corner).Normalized() * _radius;
					const Vec2 to = corner + (corners[(i + 1) % count] - corner).Normalized() * _radius;
					for (int step = 0; step <= CornerSegments; step++)
					{
						const Float32 t = static_cast<Float32>(step) / static_cast<Float32>(CornerSegments);
						points.push_back(ToScreen(from * ((1.0f - t) * (1.0f - t)) + corner * (2.0f * t * (1.0f - t)) + to * (t * t)));
					}
				}
			}

			Reverie::DrawList& draw;
			Vec2 origin;
			Float32 unit;
			Reverie::Color color;
			Reverie::Color fillColor;
			std::vector<Vec2> points;
		};

		void PaintIcon(IconPainter& _painter, EditorIcon _icon)
		{
			switch (_icon)
			{
			case EditorIcon::Folder:
				_painter.Fill({ { 1.5f, 2.5f }, { 6.0f, 2.5f }, { 8.0f, 4.5f }, { 1.5f, 4.5f } }, 0.0f);   // 폴더는 오목해서 손잡이와 몸통을 따로 채운다
				_painter.Fill({ { 1.5f, 4.5f }, { 14.5f, 4.5f }, { 14.5f, 13.5f }, { 1.5f, 13.5f } }, 0.0f);
				_painter.Shape({ { 1.5f, 2.5f }, { 6.0f, 2.5f }, { 8.0f, 4.5f }, { 14.5f, 4.5f }, { 14.5f, 13.5f }, { 1.5f, 13.5f } }, 1.0f);
				break;
			case EditorIcon::File:
				_painter.Fill({ { 3.5f, 1.5f }, { 8.5f, 1.5f }, { 12.5f, 5.5f }, { 12.5f, 14.5f }, { 3.5f, 14.5f } }, 1.0f);
				_painter.Shape({ { 3.5f, 1.5f }, { 8.5f, 1.5f }, { 12.5f, 5.5f }, { 12.5f, 14.5f }, { 3.5f, 14.5f } }, 1.0f);
				_painter.Line({ { 8.5f, 1.5f }, { 8.5f, 5.5f }, { 12.5f, 5.5f } });
				break;
			case EditorIcon::Texture:
				_painter.Fill({ { 1.5f, 2.5f }, { 14.5f, 2.5f }, { 14.5f, 13.5f }, { 1.5f, 13.5f } }, 1.0f);
				_painter.Shape({ { 1.5f, 2.5f }, { 14.5f, 2.5f }, { 14.5f, 13.5f }, { 1.5f, 13.5f } }, 1.0f);
				_painter.Circle({ 5.0f, 6.0f }, 1.0f, false);
				_painter.Line({ { 3.0f, 13.5f }, { 10.0f, 7.5f }, { 14.5f, 11.5f } });
				break;
			case EditorIcon::Scene:   // 겹쳐 놓은 층
				_painter.Fill({ { 8.0f, 2.0f }, { 14.5f, 5.5f }, { 8.0f, 9.0f }, { 1.5f, 5.5f } }, 0.5f);
				_painter.Shape({ { 8.0f, 2.0f }, { 14.5f, 5.5f }, { 8.0f, 9.0f }, { 1.5f, 5.5f } }, 0.5f);
				_painter.Line({ { 1.5f, 10.0f }, { 8.0f, 13.5f }, { 14.5f, 10.0f } });
				break;
			case EditorIcon::Model:   // 정육면체
				_painter.Fill({ { 8.0f, 1.5f }, { 13.5f, 4.5f }, { 13.5f, 11.5f }, { 8.0f, 14.5f }, { 2.5f, 11.5f }, { 2.5f, 4.5f } }, 0.75f);
				_painter.Shape({ { 8.0f, 1.5f }, { 13.5f, 4.5f }, { 13.5f, 11.5f }, { 8.0f, 14.5f }, { 2.5f, 11.5f }, { 2.5f, 4.5f } }, 0.75f);
				_painter.Line({ { 2.5f, 4.75f }, { 8.0f, 7.75f }, { 13.5f, 4.75f } });
				_painter.Line({ { 8.0f, 7.75f }, { 8.0f, 14.5f } });
				break;
			case EditorIcon::Material:   // 빛을 받은 공
				_painter.Circle({ 8.0f, 8.0f }, 6.5f, true);
				_painter.Arc({ 8.0f, 8.0f }, 3.5f, 180.0f, 270.0f);
				break;
			case EditorIcon::Shader:   // </>
				_painter.Line({ { 4.5f, 4.5f }, { 1.0f, 8.0f }, { 4.5f, 11.5f } });
				_painter.Line({ { 11.5f, 4.5f }, { 15.0f, 8.0f }, { 11.5f, 11.5f } });
				_painter.Line({ { 9.5f, 3.0f }, { 6.5f, 13.0f } });
				break;
			case EditorIcon::MinimizeWindow:
				_painter.Line({ { 3.0f, 8.5f }, { 13.0f, 8.5f } });
				break;
			case EditorIcon::MaximizeWindow:
				_painter.Shape({ { 3.5f, 3.5f }, { 12.5f, 3.5f }, { 12.5f, 12.5f }, { 3.5f, 12.5f } }, 1.0f);
				break;
			case EditorIcon::RestoreWindow:   // 겹친 창 두 개
				_painter.Shape({ { 3.5f, 5.5f }, { 10.5f, 5.5f }, { 10.5f, 12.5f }, { 3.5f, 12.5f } }, 1.0f);
				_painter.Line({ { 5.5f, 3.5f }, { 12.5f, 3.5f }, { 12.5f, 10.5f } });
				break;
			case EditorIcon::CloseWindow:
				_painter.Line({ { 3.5f, 3.5f }, { 12.5f, 12.5f } });
				_painter.Line({ { 12.5f, 3.5f }, { 3.5f, 12.5f } });
				break;
			case EditorIcon::Save:   // 디스켓
				_painter.Fill({ { 2.5f, 2.5f }, { 10.5f, 2.5f }, { 13.5f, 5.5f }, { 13.5f, 13.5f }, { 2.5f, 13.5f } }, 1.0f);
				_painter.Shape({ { 2.5f, 2.5f }, { 10.5f, 2.5f }, { 13.5f, 5.5f }, { 13.5f, 13.5f }, { 2.5f, 13.5f } }, 1.0f);
				_painter.Line({ { 5.5f, 2.5f }, { 5.5f, 5.5f }, { 9.5f, 5.5f }, { 9.5f, 2.5f } });
				_painter.Line({ { 4.5f, 13.5f }, { 4.5f, 9.5f }, { 11.5f, 9.5f }, { 11.5f, 13.5f } });
				break;
			case EditorIcon::Undo:
				_painter.Line({ { 5.5f, 3.5f }, { 2.5f, 6.5f }, { 5.5f, 9.5f } });
				_painter.Line({ { 2.5f, 6.5f }, { 10.0f, 6.5f } });
				_painter.Arc({ 10.0f, 9.5f }, 3.0f, -90.0f, 90.0f);
				_painter.Line({ { 10.0f, 12.5f }, { 6.5f, 12.5f } });
				break;
			case EditorIcon::Redo:
				_painter.Line({ { 10.5f, 3.5f }, { 13.5f, 6.5f }, { 10.5f, 9.5f } });
				_painter.Line({ { 13.5f, 6.5f }, { 6.0f, 6.5f } });
				_painter.Arc({ 6.0f, 9.5f }, 3.0f, 90.0f, 270.0f);
				_painter.Line({ { 6.0f, 12.5f }, { 9.5f, 12.5f } });
				break;
			case EditorIcon::HideGizmo:
				_painter.Shape({ { 3.5f, 2.5f }, { 12.5f, 8.0f }, { 8.2f, 9.2f }, { 6.5f, 13.5f } }, 0.5f);
				break;
			case EditorIcon::MoveGizmo:
				_painter.Line({ { 8.5f, 2.5f }, { 8.5f, 14.5f } });
				_painter.Line({ { 2.5f, 8.5f }, { 14.5f, 8.5f } });
				_painter.Line({ { 6.5f, 4.5f }, { 8.5f, 2.5f }, { 10.5f, 4.5f } });
				_painter.Line({ { 6.5f, 12.5f }, { 8.5f, 14.5f }, { 10.5f, 12.5f } });
				_painter.Line({ { 4.5f, 6.5f }, { 2.5f, 8.5f }, { 4.5f, 10.5f } });
				_painter.Line({ { 12.5f, 6.5f }, { 14.5f, 8.5f }, { 12.5f, 10.5f } });
				break;
			case EditorIcon::RotateGizmo:
				_painter.Arc({ 8.0f, 8.0f }, 5.5f, 30.0f, 180.0f);
				_painter.Arc({ 8.0f, 8.0f }, 5.5f, 180.0f, 330.0f);
				_painter.Line({ { 12.75f, 1.75f }, { 12.75f, 5.25f }, { 9.25f, 5.25f } });
				break;
			case EditorIcon::ScaleGizmo:   // 작은 상자를 바깥으로 당긴다
				_painter.Fill({ { 2.5f, 9.5f }, { 6.5f, 9.5f }, { 6.5f, 13.5f }, { 2.5f, 13.5f } }, 0.5f);
				_painter.Shape({ { 2.5f, 9.5f }, { 6.5f, 9.5f }, { 6.5f, 13.5f }, { 2.5f, 13.5f } }, 0.5f);
				_painter.Line({ { 8.0f, 8.0f }, { 13.5f, 2.5f } });
				_painter.Line({ { 9.5f, 2.5f }, { 13.5f, 2.5f }, { 13.5f, 6.5f } });
				break;
			case EditorIcon::Play:
				_painter.Fill({ { 4.5f, 2.5f }, { 13.0f, 8.0f }, { 4.5f, 13.5f } }, 0.5f);
				_painter.Shape({ { 4.5f, 2.5f }, { 13.0f, 8.0f }, { 4.5f, 13.5f } }, 0.5f);
				break;
			case EditorIcon::Stop:
				_painter.Fill({ { 3.5f, 3.5f }, { 12.5f, 3.5f }, { 12.5f, 12.5f }, { 3.5f, 12.5f } }, 1.0f);
				_painter.Shape({ { 3.5f, 3.5f }, { 12.5f, 3.5f }, { 12.5f, 12.5f }, { 3.5f, 12.5f } }, 1.0f);
				break;
			}
		}
	}

	EditorIcon GetAssetIcon(AssetType _type)
	{
		switch (_type)
		{
		case AssetType::Texture2D:
		case AssetType::TextureCube:
			return EditorIcon::Texture;
		case AssetType::Scene:
			return EditorIcon::Scene;
		case AssetType::Model:
		case AssetType::Mesh:
			return EditorIcon::Model;
		case AssetType::Material:
			return EditorIcon::Material;
		case AssetType::Shader:
		case AssetType::ShaderPipeline:
			return EditorIcon::Shader;
		default:
			return EditorIcon::File;
		}
	}

	StringView GetAssetTypeName(AssetType _type)
	{
		switch (_type)
		{
		case AssetType::Texture2D: return "Texture";
		case AssetType::TextureCube: return "Cubemap";
		case AssetType::Shader: return "Shader";
		case AssetType::ShaderPipeline: return "Pipeline";
		case AssetType::Scene: return "Scene";
		case AssetType::Model: return "Model";
		case AssetType::Mesh: return "Mesh";
		case AssetType::Material: return "Material";
		case AssetType::Script: return "Script";
		default: return "File";
		}
	}

	Reverie::Color GetAssetColor(AssetType _type)
	{
		using Reverie::Color;
		// OKLCH에서 밝기 0.78, 채도 0.095로 같고 색상만 다르다. 한 종류만 튀지 않는다. 새 색도 이 값에 맞춘다
		switch (_type)
		{
		case AssetType::Texture2D: return Color::FromBytes(120, 193, 236);   // 하늘
		case AssetType::TextureCube: return Color::FromBytes(100, 202, 207);   // 물빛
		case AssetType::Shader: return Color::FromBytes(122, 203, 168);   // 민트
		case AssetType::ShaderPipeline: return Color::FromBytes(163, 196, 131);   // 연두
		case AssetType::Scene: return Color::FromBytes(207, 181, 110);   // 달빛 노랑
		case AssetType::Model: return Color::FromBytes(197, 168, 233);   // 라벤더
		case AssetType::Mesh: return Color::FromBytes(165, 179, 244);   // 남보라
		case AssetType::Material: return Color::FromBytes(236, 158, 175);   // 분홍
		case AssetType::Script: return Color::FromBytes(233, 166, 128);   // 살구
		default: return Color::FromBytes(158, 158, 158);
		}
	}

	void DrawIcon(Reverie::Context& _gui, EditorIcon _icon, Float32 _size, Reverie::Color _color)
	{
		const Reverie::BoxScope box(_gui, { .width = Reverie::Size::Fixed(_size), .height = Reverie::Size::Fixed(_size) });
		_gui.SetBoxDrawing([_icon, _color](Reverie::DrawList& _draw, const Reverie::Rect& _rect)
			{
				IconPainter painter(_draw, _rect, _color);
				PaintIcon(painter, _icon);
			});
	}
}
