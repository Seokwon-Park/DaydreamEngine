#pragma once

#include "Base/Base.h"
#include "Base/Math/Ray.h"
#include "Base/Wrappers.h"

namespace Daydream
{
	// The triangles of a mesh in normal memory. The GPU has its own copy, but reading that back is slow.
	class MeshShape
	{
	public:
		MeshShape() = default;
		MeshShape(Array<Vector3> _positions, Array<UInt32> _indices);   // Three indices are a triangle

		// The distance to the nearest triangle of the mesh placed with _world, or nothing if there is none within _maxDistance.
		// Triangles seen from behind are not hit, because they are not drawn either. The front is where the corners go clockwise.
		Optional<Float32> FindHit(const Ray& _ray, const Matrix4x4& _world, Float32 _maxDistance) const;

	private:
		bool CanHit(const Ray& _ray, const Matrix4x4& _world, Float32 _maxDistance) const;   // Whether the ray goes through the box around the mesh

		Array<Vector3> positions;
		Array<UInt32> indices;
		Vector3 boundsMin;
		Vector3 boundsMax;
	};
}
