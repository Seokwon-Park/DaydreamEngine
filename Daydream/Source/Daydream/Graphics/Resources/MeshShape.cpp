#include "DaydreamPCH.h"
#include "MeshShape.h"

#include <algorithm>

namespace Daydream
{
	namespace
	{
		Vector3 GetMin(const Vector3& _a, const Vector3& _b) { return Vector3(std::min(_a.x, _b.x), std::min(_a.y, _b.y), std::min(_a.z, _b.z)); }
		Vector3 GetMax(const Vector3& _a, const Vector3& _b) { return Vector3(std::max(_a.x, _b.x), std::max(_a.y, _b.y), std::max(_a.z, _b.z)); }

		// Leaves only the part of _begin to _end where the ray is between _min and _max on one axis. False if nothing is left
		bool Clip(Float32 _origin, Float32 _direction, Float32 _min, Float32 _max, Float32& _begin, Float32& _end)
		{
			if (_direction == 0.0f) return _origin >= _min && _origin <= _max;

			const Float32 a = (_min - _origin) / _direction;
			const Float32 b = (_max - _origin) / _direction;
			_begin = std::max(_begin, std::min(a, b));
			_end = std::min(_end, std::max(a, b));
			return _begin <= _end;
		}

		// Comparisons are written so that NaN from a broken triangle or matrix is no hit
		Optional<Float32> FindTriangleHit(const Ray& _ray, const Vector3& _a, const Vector3& _b, const Vector3& _c)
		{
			const Vector3 ab = _b - _a;
			const Vector3 ac = _c - _a;
			const Vector3 p = Vector3::Cross(_ray.direction, ac);
			const Float32 facing = Vector3::Dot(ab, p);   // Negative from behind, 0 from the side
			if (!(facing > 0.0f)) return {};

			// u and v say where in the triangle the hit is, and are compared before the division
			const Vector3 fromA = _ray.origin - _a;
			const Float32 u = Vector3::Dot(fromA, p);
			if (!(u >= 0.0f && u <= facing)) return {};

			const Vector3 q = Vector3::Cross(fromA, ab);
			const Float32 v = Vector3::Dot(_ray.direction, q);
			if (!(v >= 0.0f && u + v <= facing)) return {};

			const Float32 distance = Vector3::Dot(ac, q) / facing;
			if (!(distance >= 0.0f)) return {};
			return distance;
		}
	}

	MeshShape::MeshShape(Array<Vector3> _positions, Array<UInt32> _indices)
		: positions(Move(_positions)), indices(Move(_indices))
	{
		if (positions.IsEmpty()) return;

		boundsMin = boundsMax = positions[0];
		for (const Vector3& position : positions)
		{
			boundsMin = GetMin(boundsMin, position);
			boundsMax = GetMax(boundsMax, position);
		}
	}

	Optional<Float32> MeshShape::FindHit(const Ray& _ray, const Matrix4x4& _world, Float32 _maxDistance) const
	{
		if (!CanHit(_ray, _world, _maxDistance)) return {};

		// The corners go into the world instead of the ray into the mesh. That also works for a mesh that is scaled flat or mirrored
		Array<Vector3> points;
		points.Reserve(positions.Size());
		for (const Vector3& position : positions) points.Add(Matrix4x4::TransformPosition(position, _world));

		Optional<Float32> nearest;
		for (UInt32 i = 0; i + 2 < indices.Size(); i += 3)
		{
			const Optional<Float32> distance = FindTriangleHit(_ray, points[indices[i]], points[indices[i + 1]], points[indices[i + 2]]);
			if (distance && *distance <= _maxDistance && (!nearest || *distance < *nearest)) nearest = distance;
		}
		return nearest;
	}

	bool MeshShape::CanHit(const Ray& _ray, const Matrix4x4& _world, Float32 _maxDistance) const
	{
		if (positions.IsEmpty()) return false;

		Vector3 worldMin = Matrix4x4::TransformPosition(boundsMin, _world);
		Vector3 worldMax = worldMin;
		for (UInt32 i = 1; i < 8; i++)
		{
			const Vector3 corner(i & 1 ? boundsMax.x : boundsMin.x, i & 2 ? boundsMax.y : boundsMin.y, i & 4 ? boundsMax.z : boundsMin.z);
			const Vector3 point = Matrix4x4::TransformPosition(corner, _world);
			worldMin = GetMin(worldMin, point);
			worldMax = GetMax(worldMax, point);
		}

		// The corners of the box and of the triangles are not rounded alike, which matters when the mesh is flat
		const Vector3 margin = GetMax(GetMax(worldMin * -1.0f, worldMin), GetMax(worldMax * -1.0f, worldMax)) * 0.00001f;
		worldMin = worldMin - margin;
		worldMax = worldMax + margin;

		Float32 begin = 0.0f;
		Float32 end = _maxDistance;
		return Clip(_ray.origin.x, _ray.direction.x, worldMin.x, worldMax.x, begin, end)
			&& Clip(_ray.origin.y, _ray.direction.y, worldMin.y, worldMax.y, begin, end)
			&& Clip(_ray.origin.z, _ray.direction.z, worldMin.z, worldMax.z, begin, end);
	}
}
