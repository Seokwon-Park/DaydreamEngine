#include "DaydreamPCH.h"
#include "EditorCamera.h"

#include "Daydream/Core/Input.h"

namespace Daydream
{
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
		transform.position = _position;
		UpdateViewMatrix();
	}

	void EditorCamera::SetRotation(Vector3 _rotation)
	{
		transform.rotation = _rotation;
		UpdateViewMatrix();
	}

	bool EditorCamera::LookAt(Vector3 _position, Vector3 _target)
	{
		const Vector3 direction = _target - _position;
		const Float32 distance = std::sqrt(direction.x * direction.x + direction.z * direction.z);   // 위에서 본 거리
		if (distance == 0.0f && direction.y == 0.0f) return false;

		transform.position = _position;
		transform.rotation = { Math::RadianToDegree(std::atan2(-direction.y, distance)), Math::RadianToDegree(std::atan2(direction.x, direction.z)), 0.0f };
		UpdateViewMatrix();
		return true;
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
