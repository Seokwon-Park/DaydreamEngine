#include "DaydreamPCH.h"
#include "EditorCamera.h"

#include "Daydream/Core/Input.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 OrbitDuration = 0.2f;   // 초

		// 수직으로 보면 좌우의 각도가 정해지지 않는다. 그때는 지금 각도에서 가까운 축에 맞춘다
		Vector3 GetLookRotation(const Vector3& _direction, Float32 _currentYaw)
		{
			const Float32 distance = std::sqrt(_direction.x * _direction.x + _direction.z * _direction.z);
			const Float32 yaw = distance > 0.0f ? Math::RadianToDegree(std::atan2(_direction.x, _direction.z)) : std::round(_currentYaw / 90.0f) * 90.0f;
			return { Math::RadianToDegree(std::atan2(-_direction.y, distance)), yaw, 0.0f };
		}

		// 반대쪽으로 한 바퀴 돌지 않게 한다
		Float32 GetNearestAngle(Float32 _angle, Float32 _current) { return _current + std::remainder(_angle - _current, 360.0f); }
	}

	EditorCamera::EditorCamera()
	{
		fovy = 60.0f;
		aspectRatio = 1.6f / 0.9f;
		orthoSize = 5.0f;
		nearPlane = 0.001f;
		farPlane = 1000.0f;

		UpdateProjectionMatrix();
	}

	void EditorCamera::Update(const Input& _input)
	{
		const Vector2& mouse{ _input.GetMouseX(), _input.GetMouseY() };
		mouseDelta = (mouse - prevMousePos);


		prevMousePos = mouse;
	}

	void EditorCamera::CameraRotate()
	{
		transform.rotation.y += mouseDelta.x * speed.rotation;
		transform.rotation.x += mouseDelta.y * speed.rotation;
	}

	void EditorCamera::CameraMove(const Input& _input, Float32 _deltaTime)
	{
		const Float32 distance = speed.movement * _deltaTime;
		if (_input.GetKeyPressed(Key::Q))
		{
			SetPosition(transform.position - transform.GetUp() * distance);
		}
		if (_input.GetKeyPressed(Key::E))
		{
			SetPosition(transform.position + transform.GetUp() * distance);
		}

		if (_input.GetKeyPressed(Key::W))
		{
			SetPosition(transform.position + transform.GetForward() * distance);
		}

		if (_input.GetKeyPressed(Key::A))
		{
			SetPosition(transform.position - transform.GetRight() * distance);
		}

		if (_input.GetKeyPressed(Key::S))
		{
			SetPosition(transform.position - transform.GetForward() * distance);
		}

		if (_input.GetKeyPressed(Key::D))
		{
			SetPosition(transform.position + transform.GetRight() * distance);
		}
	}
	void EditorCamera::ControlCameraView(const Input& _input, Float32 _deltaTime)
	{
		orbitMove = {};
		CameraRotate();
		CameraMove(_input, _deltaTime);

		UpdateViewMatrix();
	}
	CameraData EditorCamera::GetCameraData() const
	{
		CameraData data;
		data.transform = transform;
		data.viewProj = viewProjData; 
		return data;
	}

	void EditorCamera::SetPosition(Vector3 _position)
	{
		orbitMove = {};
		transform.position = _position;
		UpdateViewMatrix();
	}

	void EditorCamera::SetRotation(Vector3 _rotation)
	{
		orbitMove = {};
		transform.rotation = _rotation;
		UpdateViewMatrix();
	}

	bool EditorCamera::LookAt(Vector3 _position, Vector3 _target)
	{
		const Vector3 direction = _target - _position;
		if (direction == Vector3()) return false;

		orbitMove = {};
		transform.position = _position;
		transform.rotation = GetLookRotation(direction, 0.0f);
		UpdateViewMatrix();
		return true;
	}

	Ray EditorCamera::GetRay(Vector2 _point) const
	{
		const Matrix4x4& projection = viewProjData.projectionMatrix;
		return { transform.position, GetForward() + GetRight() * (_point.x / projection[0][0]) + GetUp() * (_point.y / projection[1][1]) };
	}

	void EditorCamera::Orbit(const Vector3& _pivot, const Vector3& _rotation)
	{
		orbitMove = {};
		TurnAround(_pivot, _rotation);
	}

	void EditorCamera::StartOrbit(const Vector3& _pivot, const Vector3& _direction)
	{
		const Vector3 from = transform.rotation;
		Vector3 to = GetLookRotation(_direction, from.y);
		to.x = GetNearestAngle(to.x, from.x);
		to.y = GetNearestAngle(to.y, from.y);
		to.z = GetNearestAngle(to.z, from.z);
		orbitMove = OrbitMove{ _pivot, from, to };
	}

	void EditorCamera::UpdateOrbit(Float32 _deltaTime)
	{
		if (!orbitMove) return;

		orbitMove->time += _deltaTime;
		const Float32 t = Math::Clamp(orbitMove->time / OrbitDuration, 0.0f, 1.0f);
		const Float32 eased = t * t * (3.0f - 2.0f * t);
		TurnAround(orbitMove->pivot, orbitMove->from + (orbitMove->to - orbitMove->from) * eased);
		if (t >= 1.0f) orbitMove = {};
	}

	void EditorCamera::TurnAround(const Vector3& _pivot, const Vector3& _rotation)
	{
		// 카메라에서 본 _pivot의 위치는 그대로다
		const Vector3 offset = _pivot - transform.position;
		const Float32 right = Vector3::Dot(offset, GetRight());
		const Float32 up = Vector3::Dot(offset, GetUp());
		const Float32 forward = Vector3::Dot(offset, GetForward());
		transform.rotation = _rotation;
		transform.position = _pivot - GetRight() * right - GetUp() * up - GetForward() * forward;
		UpdateViewMatrix();
	}

	void EditorCamera::UpdateAspectRatio(UInt32 _width, UInt32 _height)
	{
		aspectRatio = static_cast<Float32>(_width) / _height;
		UpdateProjectionMatrix();
	}


	void EditorCamera::UpdateViewProjectionMatrix()
	{
		viewProjData.viewProjectionMatrix = viewProjData.viewMatrix * viewProjData.projectionMatrix;
	}
	void EditorCamera::UpdateViewMatrix()
	{
		viewProjData.viewMatrix = Matrix4x4::CreateLookToLH(transform.position, transform.GetForward(), transform.GetUp());
		UpdateViewProjectionMatrix();
	}

	void EditorCamera::UpdateProjectionMatrix()
	{
		switch (projectionType)
		{
		case ProjectionType::Perspective:
			viewProjData.projectionMatrix = Matrix4x4::CreatePerspectiveLH(Math::DegreeToRadian(fovy), aspectRatio, nearPlane, farPlane);
			break;
		case ProjectionType::Orthographic:
		{
			viewProjData.projectionMatrix = Matrix4x4::CreateOrthographicLH(-orthoSize * aspectRatio, orthoSize * aspectRatio, -orthoSize, orthoSize, nearPlane, farPlane);
			break;
		}
		default:
			break;
		}
		UpdateViewProjectionMatrix();
	}
}
