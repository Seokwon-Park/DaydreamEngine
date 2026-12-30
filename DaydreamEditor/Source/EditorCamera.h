#pragma once

#include "Daydream.h"

namespace Daydream
{
	class EditorCamera
	{
	public:
		EditorCamera();

		void Update(const Input& _input);

		void CameraRotate();
		void CameraMove(const Input& _input, Float32 _deltaTime);

		void ControlCameraView(const Input& _input, Float32 _deltaTime);

		inline const Matrix4x4& GetViewMatrix() const { return viewProjData.viewMatrix; }
		inline const Matrix4x4& GetProjectionMatrix() const { return viewProjData.projectionMatrix; };
		inline const Matrix4x4& GetViewProjectionMatrix() const { return viewProjData.viewProjectionMatrix; }
		CameraData GetCameraData() const;
		 
		Vector3 GetForward() const{return transform.GetForward();}
		Vector3 GetUp() const{return transform.GetUp();}
		Vector3 GetRight() const{return Vector3::Cross(GetUp(), GetForward());}

		void SetPosition(Vector3 _position);
		void SetRotation(Vector3 _rotation);   // 도
		bool LookAt(Vector3 _position, Vector3 _target);   // _position에서 _target을 본다. 두 곳이 같으면 그대로 두고 false

		// _pivot을 화면의 같은 자리에 두고 그 둘레를 돈다
		void Orbit(const Vector3& _pivot, const Vector3& _rotation);
		void StartOrbit(const Vector3& _pivot, const Vector3& _direction);   // 잠깐 동안 돌아서 _direction을 보게 된다
		void UpdateOrbit(Float32 _deltaTime);

		inline Vector3 GetPosition() const { return transform.position; }
		inline Vector3 GetRotation() const { return transform.rotation; }

		void UpdateAspectRatio(UInt32 _width, UInt32 _height);
		void SetProjectionType(ProjectionType _type) { projectionType = _type; }

		inline const Transform& GetTransform() const { return transform; }


	private:
		// 돌고 있는 동안의 처음과 끝
		struct OrbitMove
		{
			Vector3 pivot;
			Vector3 from;
			Vector3 to;
			Float32 time = 0.0f;
		};

		void TurnAround(const Vector3& _pivot, const Vector3& _rotation);
		void UpdateViewProjectionMatrix();
		void UpdateViewMatrix();
		void UpdateProjectionMatrix();

		Transform transform;
		Optional<OrbitMove> orbitMove;   // 카메라를 다른 방법으로 움직이면 멈춘다

		ViewProjectionData viewProjData;

		Float32 nearPlane, farPlane;
		Float32 fovy;
		Float32 orthoSize;
		Float32 aspectRatio;

		ProjectionType projectionType = ProjectionType::Perspective;

		//Editor Var
		Vector2 mouseDelta = Vector2(0, 0);
		Vector2 prevMousePos = Vector2(0, 0);

		float rotationSpeed = 1.0f;
		float moveSpeed = 0.01f;
		bool isDragging = false;
	};
}