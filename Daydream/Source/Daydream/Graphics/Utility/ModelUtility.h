#pragma once

#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	// What the model loaders have in common
	class ModelUtility
	{
	public:
		static bool ReadFile(const Path& _path, String& _outBytes);

		// Model files are right-handed with y up, the engine is left-handed: z is negated everywhere.
		// The corners of each triangle have to be reversed too.
		static Vector3 ToLeftHanded(const Vector3& _vector) { return Vector3(_vector.x, _vector.y, -_vector.z); }
		static Matrix4x4 ToLeftHanded(const Matrix4x4& _matrix);

		// Makes up what the renderer needs but the file didn't have:
		// normals, tangents, a material for every mesh and different names for all meshes.
		static void FillMissing(ModelData& _model);

	private:
		ModelUtility() = default;
	};
}
