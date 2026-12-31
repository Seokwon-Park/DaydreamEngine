#pragma once

#include "Daydream.h"
#include "Base/Math/Ray.h"

namespace Daydream
{
	struct CameraSpeed
	{
		static constexpr Float32 MinRotation = 0.01f;
		static constexpr Float32 MaxRotation = 1.0f;
		static constexpr Float32 MinMovement = 0.01f;
		static constexpr Float32 MaxMovement = 1000.0f;

		Float32 rotation = 0.15f;   // 마우스가 1픽셀 움직일 때 도는 각도. 도
		Float32 movement = 1.0f;    // 1초에 움직이는 거리

		bool operator==(const CameraSpeed& _other) const { return rotation == _other.rotation && movement == _other.movement; }
	};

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

		// 화면의 한 점을 지나는 광선. _point는 왼쪽 아래가 (-1, -1), 오른쪽 위가 (1, 1)이다. 원근 투영에서만 쓴다
		// direction은 앞으로 1만큼 간다. 그래서 광선 위의 거리가 곧 깊이이고, GetFarPlane보다 멀면 그려지지 않는다
		Ray GetRay(Vector2 _point) const;
		Float32 GetFarPlane() const { return farPlane; }

		void UpdateAspectRatio(UInt32 _width, UInt32 _height);
		const CameraSpeed& GetSpeed() const { return speed; }
		void SetSpeed(const CameraSpeed& _speed) { speed = _speed; }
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

		CameraSpeed speed;
		bool isDragging = false;
	};
}