#include "DaydreamPCH.h"
#include "TransformGizmo.h"

#include "../EditorCamera.h"

namespace Daydream
{
	namespace
	{
		using GuiColor = Reverie::Color;   // 엔진에도 Color가 있다
		using Reverie::Vec2;

		// 화면 픽셀
		constexpr Float32 AxisLength = 90.0f;
		constexpr Float32 ScreenRingRadius = 106.0f;
		constexpr Float32 CenterRadius = 7.0f;
		constexpr Float32 HitDistance = 7.0f;
		constexpr Float32 ArrowLength = 14.0f;
		constexpr Float32 ArrowWidth = 5.0f;
		constexpr Float32 LineThickness = 2.5f;
		constexpr Float32 ScaleSpeed = 1.0f / 100.0f;   // 가운데를 잡고 1픽셀 끌 때

		// 축 길이에 대한 비율
		constexpr Float32 AxisStart = 0.15f;
		constexpr Float32 PlaneStart = 0.3f;
		constexpr Float32 PlaneEnd = 0.55f;

		constexpr Int32 RingSegments = 64;
		constexpr Float32 MinScaleFactor = 0.001f;

		constexpr GuiColor AxisColors[3] = { GuiColor::FromBytes(228, 74, 74), GuiColor::FromBytes(122, 196, 72), GuiColor::FromBytes(74, 134, 236) };
		constexpr GuiColor CenterColor = GuiColor::FromBytes(214, 214, 214);
		constexpr GuiColor ActiveColor = GuiColor::FromBytes(255, 200, 64);

		GuiColor WithAlpha(GuiColor _color, UInt8 _alpha) { return GuiColor::FromBytes(_color.R(), _color.G(), _color.B(), _alpha); }

		Float32 GetSegmentDistance(Vec2 _point, Vec2 _from, Vec2 _to)
		{
			const Vec2 line = _to - _from;
			const Float32 lengthSq = line.LengthSq();
			const Float32 t = lengthSq > 0.0f ? std::clamp(Vec2::Dot(_point - _from, line) / lengthSq, 0.0f, 1.0f) : 0.0f;
			return Vec2::Distance(_point, _from + line * t);
		}

		bool IsInsideConvex(Vec2 _point, const std::vector<Vec2>& _corners)
		{
			bool hasLeft = false;
			bool hasRight = false;
			for (UInt64 i = 0; i < _corners.size(); i++)
			{
				const Vec2 from = _corners[i];
				const Float32 side = Vec2::Cross(_corners[(i + 1) % _corners.size()] - from, _point - from);
				hasLeft |= side < 0.0f;
				hasRight |= side > 0.0f;
			}
			return hasLeft != hasRight;
		}

		Matrix4x4 WithoutTranslation(Matrix4x4 _matrix)
		{
			_matrix[3][0] = _matrix[3][1] = _matrix[3][2] = 0.0f;
			return _matrix;
		}

		Matrix4x4 GetRotationMatrix(const Vector3& _eulerDegrees)
		{
			return Matrix4x4::CreateRotation(Quaternion(Math::DegreeToRadian(_eulerDegrees)));
		}

		bool IsFinite(const Vector3& _vector) { return std::isfinite(_vector.x) && std::isfinite(_vector.y) && std::isfinite(_vector.z); }
	}

	// 카메라와 화면 사이의 계산
	struct TransformGizmo::View
	{
		Reverie::Rect rect;
		const EditorCamera& camera;

		Float32 GetDepth(const Vector3& _point) const { return Vector3::Dot(_point - camera.GetPosition(), camera.GetForward()); }

		// 카메라 뒤에 있으면 값이 없다
		std::optional<Vec2> Project(const Vector3& _point) const
		{
			if (GetDepth(_point) < 0.01f) return std::nullopt;
			const Vector3 clip = Matrix4x4::TransformPosition(_point, camera.GetViewProjectionMatrix());
			return Vec2(rect.x + (clip.x * 0.5f + 0.5f) * rect.w, rect.y + (0.5f - clip.y * 0.5f) * rect.h);
		}

		// 하나라도 카메라 뒤에 있으면 비어 있다
		std::vector<Vec2> Project(const std::vector<Vector3>& _points) const
		{
			std::vector<Vec2> result;
			for (const Vector3& point : _points)
			{
				const std::optional<Vec2> projected = Project(point);
				if (!projected) return {};
				result.push_back(*projected);
			}
			return result;
		}

		// 카메라에서 _mouse 쪽으로 가는 방향
		Vector3 GetRay(Vec2 _mouse) const
		{
			const Matrix4x4& projection = camera.GetProjectionMatrix();
			const Float32 x = ((_mouse.x - rect.x) / rect.w * 2.0f - 1.0f) / projection[0][0];
			const Float32 y = (1.0f - (_mouse.y - rect.y) / rect.h * 2.0f) / projection[1][1];
			return (camera.GetForward() + camera.GetRight() * x + camera.GetUp() * y).Normalized();
		}

		// _point의 거리에서 화면의 1픽셀이 되는 길이
		Float32 GetPixelSize(const Vector3& _point) const { return 2.0f * GetDepth(_point) / (camera.GetProjectionMatrix()[1][1] * rect.h); }

		Vector3 GetDirectionToEye(const Vector3& _point) const { return (camera.GetPosition() - _point).Normalized(); }

		// 마우스 아래의 선과 가장 가까운 축 위의 위치. 카메라 뒤쪽이거나 축과 나란하면 값이 없다
		std::optional<Float32> FindOnAxis(Vec2 _mouse, const Vector3& _origin, const Vector3& _axis) const
		{
			const Vector3 ray = GetRay(_mouse);
			const Vector3 toOrigin = _origin - camera.GetPosition();
			const Float32 alignment = Vector3::Dot(_axis, ray);
			const Float32 denominator = 1.0f - alignment * alignment;
			if (denominator < 0.0001f) return std::nullopt;

			const Float32 position = (alignment * Vector3::Dot(ray, toOrigin) - Vector3::Dot(_axis, toOrigin)) / denominator;
			const Float32 distance = Vector3::Dot(ray, toOrigin) + position * alignment;
			if (distance <= 0.0f) return std::nullopt;
			return position;
		}

		std::optional<Vector3> FindOnPlane(Vec2 _mouse, const Vector3& _origin, const Vector3& _normal) const
		{
			const Vector3 ray = GetRay(_mouse);
			const Float32 slope = Vector3::Dot(ray, _normal);
			if (std::abs(slope) < 0.0001f) return std::nullopt;

			const Float32 distance = Vector3::Dot(_origin - camera.GetPosition(), _normal) / slope;
			if (distance <= 0.0f) return std::nullopt;
			return camera.GetPosition() + ray * distance;
		}
	};

	bool TransformGizmo::Update(const Reverie::InputState& _input, const Reverie::ButtonState& _viewport, const Reverie::Rect& _rect,
		const EditorCamera& _camera, const Matrix4x4& _parentWorld, Transform& _local)
	{
		if (!_viewport.held) draggedHandle = None;
		if (draggedHandle == None) mode = nextMode;

		Place(_parentWorld, _local);
		const View view{ _rect, _camera };
		isVisible = mode != GizmoMode::None && !_rect.IsEmpty() && IsFinite(origin) && view.Project(origin).has_value();
		hoveredHandle = None;
		if (!isVisible)
		{
			draggedHandle = None;
			return false;
		}

		if (draggedHandle == None)
		{
			if (_viewport.hovered) hoveredHandle = FindHandle(view, _input.mousePosition);
			if (hoveredHandle != None && _viewport.held && _input.IsPressed(Reverie::MouseButton::Left))
			{
				BeginDrag(view, hoveredHandle, _input.mousePosition, _local);
			}
			return false;
		}

		if (!Drag(view, _input.mousePosition, _parentWorld, _local)) return false;
		Place(_parentWorld, _local);
		return true;
	}

	void TransformGizmo::Hide()
	{
		isVisible = false;
		hoveredHandle = None;
		draggedHandle = None;
	}

	void TransformGizmo::Place(const Matrix4x4& _parentWorld, const Transform& _local)
	{
		origin = Matrix4x4::TransformPosition(_local.position, _parentWorld);

		const Vector3 units[3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
		const Matrix4x4 rotation = GetRotationMatrix(_local.rotation) * WithoutTranslation(_parentWorld);
		for (Int32 i = 0; i < 3; i++)
		{
			const Vector3 axis = mode == GizmoMode::Scale ? Matrix4x4::TransformDirection(units[i], rotation) : units[i];
			axes[i] = axis.LengthSq() > 0.0f ? axis.Normalized() : units[i];
		}
	}

	Vector3 TransformGizmo::GetNormal(const View& _view, Handle _handle) const
	{
		return _handle == Center ? _view.camera.GetForward() : axes[_handle % 3];
	}

	std::vector<Vector3> TransformGizmo::GetPlaneCorners(const View& _view, Int32 _axis) const
	{
		if (std::abs(Vector3::Dot(axes[_axis], _view.GetDirectionToEye(origin))) < 0.15f) return {};

		const Float32 length = _view.GetPixelSize(origin) * AxisLength;
		const Vector3 u = axes[(_axis + 1) % 3] * length;
		const Vector3 v = axes[(_axis + 2) % 3] * length;
		return
		{
			origin + u * PlaneStart + v * PlaneStart,
			origin + u * PlaneEnd + v * PlaneStart,
			origin + u * PlaneEnd + v * PlaneEnd,
			origin + u * PlaneStart + v * PlaneEnd,
		};
	}

	std::vector<Vector3> TransformGizmo::GetRing(const View& _view, Handle _handle) const
	{
		const bool isScreen = _handle == Center;
		const Float32 radius = _view.GetPixelSize(origin) * (isScreen ? ScreenRingRadius : AxisLength);
		const Vector3 u = (isScreen ? _view.camera.GetRight() : axes[(_handle + 1) % 3]) * radius;
		const Vector3 v = (isScreen ? _view.camera.GetUp() : axes[(_handle + 2) % 3]) * radius;

		std::vector<Vector3> points;
		for (Int32 i = 0; i <= RingSegments; i++)
		{
			const Float32 angle = Math::DegreeToRadian(360.0f * static_cast<Float32>(i % RingSegments) / RingSegments);
			points.push_back(origin + u * std::cos(angle) + v * std::sin(angle));
		}
		return points;
	}

	std::vector<std::vector<Vec2>> TransformGizmo::GetRingLines(const View& _view, Handle _handle, bool _whole) const
	{
		// 거의 마주 보는 고리는 뒤쪽도 겹치지 않으므로 다 보인다
		const Vector3 toEye = _view.GetDirectionToEye(origin);
		const bool isWhole = _whole || _handle == Center || std::abs(Vector3::Dot(axes[_handle], toEye)) > 0.8f;
		std::vector<std::vector<Vec2>> lines(1);
		for (const Vector3& point : GetRing(_view, _handle))
		{
			const bool isFront = isWhole || Vector3::Dot((point - origin).Normalized(), toEye) > -0.05f;
			const std::optional<Vec2> projected = isFront ? _view.Project(point) : std::nullopt;
			if (projected) lines.back().push_back(*projected);
			else if (!lines.back().empty()) lines.emplace_back();
		}
		return lines;
	}

	TransformGizmo::Handle TransformGizmo::FindHandle(const View& _view, Vec2 _mouse) const
	{
		Handle nearest = None;
		Float32 nearestDistance = HitDistance;
		const auto addSegment = [&](Handle _handle, Vec2 _from, Vec2 _to)
			{
				const Float32 distance = GetSegmentDistance(_mouse, _from, _to);
				if (distance >= nearestDistance) return;
				nearest = _handle;
				nearestDistance = distance;
			};

		if (mode == GizmoMode::Rotate)
		{
			for (const Handle handle : { AxisX, AxisY, AxisZ, Center })
			{
				for (const std::vector<Vec2>& line : GetRingLines(_view, handle, false))
				{
					for (UInt64 i = 1; i < line.size(); i++) addSegment(handle, line[i - 1], line[i]);
				}
			}
			return nearest;
		}

		if (Vec2::Distance(_mouse, *_view.Project(origin)) <= CenterRadius + 2.0f) return Center;

		if (mode == GizmoMode::Translate)
		{
			for (Int32 axis = 0; axis < 3; axis++)
			{
				const std::vector<Vec2> corners = _view.Project(GetPlaneCorners(_view, axis));
				if (!corners.empty() && IsInsideConvex(_mouse, corners)) return static_cast<Handle>(PlaneX + axis);
			}
		}

		const Float32 length = _view.GetPixelSize(origin) * AxisLength;
		for (Int32 axis = 0; axis < 3; axis++)
		{
			const std::optional<Vec2> from = _view.Project(origin + axes[axis] * length * AxisStart);
			const std::optional<Vec2> to = _view.Project(origin + axes[axis] * length);
			if (from && to) addSegment(static_cast<Handle>(axis), *from, *to);
		}
		return nearest;
	}

	void TransformGizmo::BeginDrag(const View& _view, Handle _handle, Vec2 _mouse, const Transform& _local)
	{
		startLocal = _local;
		startOrigin = origin;
		startMouse = _mouse;
		startNormal = GetNormal(_view, _handle);

		if (mode == GizmoMode::Rotate)
		{
			// 잡은 점이 고리를 따라 움직이는 방향을 화면에서 구한다. 고리를 옆에서 보아도 된다
			std::vector<Vector3> ring = GetRing(_view, _handle);
			const auto getDistance = [&](const Vector3& _point)
				{
					const std::optional<Vec2> projected = _view.Project(_point);
					return projected ? Vec2::Distance(*projected, _mouse) : std::numeric_limits<Float32>::max();
				};
			const auto getDirection = [&](const Vector3& _point)
				{
					const Matrix4x4 step = Matrix4x4::CreateRotation(Quaternion::FromAxisAngle(startNormal, 0.1f));
					const std::optional<Vec2> from = _view.Project(_point);
					const std::optional<Vec2> to = _view.Project(origin + Matrix4x4::TransformDirection(_point - origin, step));
					return from && to ? *to - *from : Vec2();
				};

			const Vector3 toEye = _view.GetDirectionToEye(origin);
			const Vector3 grabbed = *std::min_element(ring.begin(), ring.end(), [&](const Vector3& _a, const Vector3& _b)
				{
					// 겹쳐 보이는 앞뒤의 점 중에서는 앞의 것을 잡는다
					const bool isFrontA = Vector3::Dot(_a - origin, toEye) >= 0.0f;
					const bool isFrontB = Vector3::Dot(_b - origin, toEye) >= 0.0f;
					const Float32 difference = getDistance(_a) - getDistance(_b);
					return std::abs(difference) < 2.0f && isFrontA != isFrontB ? isFrontA : difference < 0.0f;
				});
			rotateDirection = getDirection(grabbed);

			// 옆에서 본 고리의 끝에서는 눈 쪽으로 움직여서 방향이 없다. 가장 앞의 점은 언제나 옆으로 움직인다
			if (rotateDirection.Length() < 3.0f)
			{
				rotateDirection = getDirection(*std::max_element(ring.begin(), ring.end(), [&](const Vector3& _a, const Vector3& _b)
					{
						return Vector3::Dot(_a - origin, toEye) < Vector3::Dot(_b - origin, toEye);
					}));
			}
			if (rotateDirection.LengthSq() == 0.0f) return;
			rotateDirection = rotateDirection.Normalized();
		}
		else if (_handle <= AxisZ)
		{
			const std::optional<Float32> position = _view.FindOnAxis(_mouse, origin, startNormal);
			if (!position || std::abs(*position) < Math::Epsilon) return;
			startAxisPosition = *position;
		}
		else if (mode == GizmoMode::Translate)
		{
			const std::optional<Vector3> hit = _view.FindOnPlane(_mouse, origin, startNormal);
			if (!hit) return;
			startHit = *hit;
		}
		draggedHandle = _handle;
	}

	bool TransformGizmo::Drag(const View& _view, Vec2 _mouse, const Matrix4x4& _parentWorld, Transform& _local) const
	{
		// 누르기만 했을 때 회전값의 표현이 바뀌지 않게 한다
		if (_mouse == startMouse)
		{
			_local = startLocal;
			return true;
		}

		Transform result = startLocal;
		switch (mode)
		{
		case GizmoMode::Translate:
		{
			Vector3 movement;
			if (draggedHandle <= AxisZ)
			{
				const std::optional<Float32> position = _view.FindOnAxis(_mouse, startOrigin, startNormal);
				if (!position) return false;
				movement = startNormal * (*position - startAxisPosition);
			}
			else
			{
				const std::optional<Vector3> hit = _view.FindOnPlane(_mouse, startOrigin, startNormal);
				if (!hit) return false;
				movement = *hit - startHit;
			}
			result.position = Matrix4x4::TransformPosition(startOrigin + movement, _parentWorld.Inversed());
			if (!IsFinite(result.position)) return false;
			break;
		}
		case GizmoMode::Rotate:
		{
			const Float32 radius = draggedHandle == Center ? ScreenRingRadius : AxisLength;
			const Float32 angle = Vec2::Dot(_mouse - startMouse, rotateDirection) / radius;
			const Matrix4x4 rotation = Matrix4x4::CreateRotation(Quaternion::FromAxisAngle(startNormal, angle));
			const Matrix4x4 parent = WithoutTranslation(_parentWorld);
			Vector3 position;
			Vector3 scale;
			if (!Transform::Decompose(GetRotationMatrix(startLocal.rotation) * parent * rotation * parent.Inversed(), position, result.rotation, scale)) return false;
			if (!IsFinite(result.rotation)) return false;
			break;
		}
		case GizmoMode::Scale:
		{
			if (draggedHandle == Center)
			{
				result.scale *= std::max(1.0f + (_mouse.x - startMouse.x + startMouse.y - _mouse.y) * ScaleSpeed, MinScaleFactor);
			}
			else
			{
				const std::optional<Float32> position = _view.FindOnAxis(_mouse, startOrigin, startNormal);
				if (!position) return false;
				result.scale[draggedHandle] *= std::max(*position / startAxisPosition, MinScaleFactor);
			}
			break;
		}
		default: return false;
		}

		_local = result;
		return true;
	}

	void TransformGizmo::Draw(Reverie::DrawList& _draw, const Reverie::Rect& _rect, const EditorCamera& _camera) const
	{
		const View view{ _rect, _camera };
		const std::optional<Vec2> center = view.Project(origin);
		if (!isVisible || !center) return;

		// 뒤로 가는 축이 앞의 것에 가려지게 한다
		Int32 order[3] = { AxisX, AxisY, AxisZ };
		const Vector3 toEye = view.GetDirectionToEye(origin);
		std::sort(std::begin(order), std::end(order), [&](Int32 _a, Int32 _b) { return Vector3::Dot(axes[_a], toEye) < Vector3::Dot(axes[_b], toEye); });

		_draw.PushClipRect(_rect);
		if (mode == GizmoMode::Rotate)
		{
			DrawRing(_draw, view, Center);
			for (const Int32 axis : order) DrawRing(_draw, view, static_cast<Handle>(axis));
		}
		else
		{
			for (const Int32 axis : order)
			{
				if (mode == GizmoMode::Translate) DrawPlane(_draw, view, axis);
			}
			for (const Int32 axis : order) DrawAxis(_draw, view, axis);
			const bool isActive = hoveredHandle == Center || draggedHandle == Center;
			_draw.AddRectFilled({ center->x - CenterRadius, center->y - CenterRadius, CenterRadius * 2.0f, CenterRadius * 2.0f },
				isActive ? ActiveColor : CenterColor, mode == GizmoMode::Translate ? CenterRadius : 1.0f);
		}
		_draw.PopClipRect();
	}

	void TransformGizmo::DrawAxis(Reverie::DrawList& _draw, const View& _view, Int32 _axis) const
	{
		const Float32 length = _view.GetPixelSize(origin) * AxisLength;
		const std::optional<Vec2> from = _view.Project(origin + axes[_axis] * length * AxisStart);
		const std::optional<Vec2> to = _view.Project(origin + axes[_axis] * length);
		if (!from || !to) return;

		const GuiColor color = hoveredHandle == _axis || draggedHandle == _axis ? ActiveColor : AxisColors[_axis];
		if (mode == GizmoMode::Scale)
		{
			_draw.AddLine(*from, *to, color, LineThickness);
			_draw.AddRectFilled({ to->x - ArrowWidth, to->y - ArrowWidth, ArrowWidth * 2.0f, ArrowWidth * 2.0f }, color);
			return;
		}

		// 카메라 쪽을 보는 축은 화면에서 짧으므로 화살촉도 함께 줄인다
		const Float32 screenLength = Vec2::Distance(*from, *to);
		if (screenLength < 1.0f) return;
		const Vec2 direction = (*to - *from) / screenLength;
		const Vec2 side = Vec2(-direction.y, direction.x) * ArrowWidth;
		const Vec2 neck = *to - direction * std::min(ArrowLength, screenLength);
		const Vec2 head[] = { *to, neck + side, neck - side };
		_draw.AddLine(*from, neck, color, LineThickness);
		_draw.AddConvexFilled(head, color);
	}

	void TransformGizmo::DrawPlane(Reverie::DrawList& _draw, const View& _view, Int32 _axis) const
	{
		const std::vector<Vec2> corners = _view.Project(GetPlaneCorners(_view, _axis));
		if (corners.empty()) return;

		const Handle handle = static_cast<Handle>(PlaneX + _axis);
		const GuiColor color = hoveredHandle == handle || draggedHandle == handle ? ActiveColor : AxisColors[_axis];
		_draw.AddConvexFilled(corners, WithAlpha(color, 90));
		_draw.AddPolyline(corners, color, 1.0f, true);
	}

	void TransformGizmo::DrawRing(Reverie::DrawList& _draw, const View& _view, Handle _handle) const
	{
		const bool isDragged = draggedHandle == _handle;
		const GuiColor color = isDragged || hoveredHandle == _handle ? ActiveColor : _handle == Center ? CenterColor : AxisColors[_handle];
		for (const std::vector<Vec2>& line : GetRingLines(_view, _handle, isDragged))
		{
			_draw.AddPolyline(line, color, _handle == Center ? 1.5f : LineThickness);
		}
	}
}
