#pragma once

#include "Daydream/Enum/RendererEnums.h"

namespace Daydream
{
	class Camera
	{
	public:
		Camera();
		~Camera();

		virtual void Update(Float32 _deltaTime);



		void SetProjectionType(ProjectionType _type) { projectionType = _type; }

	protected:
		void UpdateViewProjectionMatrix();
		void UpdateViewMatrix();
		void UpdateProjectionMatrix();

		Float32 nearPlane, farPlane;
		Float32 fovy;
		Float32 orthoSize;
		Float32 aspectRatio;

		ProjectionType projectionType = ProjectionType::Perspective;
	};
}