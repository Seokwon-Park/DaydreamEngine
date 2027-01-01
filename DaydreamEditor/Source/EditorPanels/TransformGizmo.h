#pragma once

#include "Daydream.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	class EditorCamera;

	enum class GizmoMode
	{
		None,
		Translate,   // 월드 축을 따라 옮긴다
		Rotate,      // 월드 축을 중심으로 돌린다
		Scale,       // 물체의 축을 따라 키운다
	};

	// 뷰포트에서 고른 물체를 끌어서 바꾸는 손잡이. 화면에서의 크기는 거리와 상관없이 같다.
	class TransformGizmo
	{
	public:
		// 끄는 중에 바꾸면 놓은 뒤부터 적용된다
		void SetMode(GizmoMode _mode) { nextMode = _mode; }
		GizmoMode GetMode() const { return nextMode; }

		// 마우스를 읽고 끌었으면 _local을 바꿔 true를 돌려준다. _viewport는 _rect에 놓인 위젯의 이번 프레임 상태다.
		// 축마다 바꾸는 값만 건드리므로 옮기는 동안 회전값이 달라지지 않는다.
		bool Update(const Reverie::InputState& _input, const Reverie::ButtonState& _viewport, const Reverie::Rect& _rect,
			const EditorCamera& _camera, const Matrix4x4& _parentWorld, Transform& _local);
		bool IsUsed() const { return hoveredHandle != None || draggedHandle != None; }   // 마우스가 손잡이 위에 있거나 손잡이를 끌고 있다
		void Hide();   // 고른 것이 없거나 다른 것을 골랐다. 끌던 것도 놓는다

		void Draw(Reverie::DrawList& _draw, const Reverie::Rect& _rect, const EditorCamera& _camera) const;
	private:
		// Rotate의 Center는 화면을 마주 보는 고리다
		enum Handle : Int32 { None = -1, AxisX, AxisY, AxisZ, PlaneX, PlaneY, PlaneZ, Center };   // PlaneX는 X축에 수직인 YZ 평면

		struct View;

		void Place(const Matrix4x4& _parentWorld, const Transform& _local);
		Handle FindHandle(const View& _view, Reverie::Vec2 _mouse) const;
		Vector3 GetNormal(const View& _view, Handle _handle) const;
		Array<Vector3> GetPlaneCorners(const View& _view, Int32 _axis) const;     // 너무 비스듬해서 보이지 않으면 비어 있다
		Array<Vector3> GetRing(const View& _view, Handle _handle) const;          // 첫 점이 끝에 한 번 더 있다
		Array<Array<Reverie::Vec2>> GetRingLines(const View& _view, Handle _handle, bool _whole) const;   // 물체 뒤로 돌아간 쪽은 뺀다

		void BeginDrag(const View& _view, Handle _handle, Reverie::Vec2 _mouse, const Transform& _local);
		bool Drag(const View& _view, Reverie::Vec2 _mouse, const Matrix4x4& _parentWorld, Transform& _local) const;

		void DrawAxis(Reverie::DrawList& _draw, const View& _view, Int32 _axis) const;
		void DrawPlane(Reverie::DrawList& _draw, const View& _view, Int32 _axis) const;
		void DrawRing(Reverie::DrawList& _draw, const View& _view, Handle _handle) const;

		GizmoMode mode = GizmoMode::None;
		GizmoMode nextMode = GizmoMode::None;
		bool isVisible = false;
		Vector3 origin;
		Vector3 axes[3];

		Handle hoveredHandle = None;
		Handle draggedHandle = None;

		// 끌기 시작할 때의 값. 늘 여기서부터 다시 계산하므로 오차가 쌓이지 않는다
		Transform startLocal;
		Vector3 startOrigin;
		Vector3 startNormal;               // 옮길 평면이나 돌리는 축
		Vector3 startHit;
		Float32 startAxisPosition = 0.0f;
		Reverie::Vec2 startMouse;
		Reverie::Vec2 rotateDirection;     // 화면에서 이쪽으로 끌면 양의 방향으로 돈다
	};
}
