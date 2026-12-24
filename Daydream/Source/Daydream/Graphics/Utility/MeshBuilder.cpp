#include "DaydreamPCH.h"
#include "MeshBuilder.h"

namespace Daydream
{
	namespace
	{
		// Cuts a polygon into triangles by cutting off one corner at a time.
		// _outCorners gets three indices into _points per triangle, in the order the polygon goes.
		void Triangulate(const Array<Vector3>& _points, Array<UInt32>& _outCorners)
		{
			_outCorners.Clear();

			Vector3 normal;
			for (UInt32 i = 1; i + 1 < _points.Size(); i++)
			{
				normal += Vector3::Cross(_points[i] - _points[0], _points[i + 1] - _points[0]);
			}

			Array<UInt32> left(_points.Size());
			for (UInt32 i = 0; i < left.Size(); i++) left[i] = i;

			auto isLeftTurn = [&](UInt32 _a, UInt32 _b, UInt32 _c)
			{
				return Vector3::Dot(Vector3::Cross(_points[_b] - _points[_a], _points[_c] - _points[_b]), normal) > 0.0f;
			};
			auto canCut = [&](UInt64 _corner)
			{
				const UInt32 a = left[(_corner + left.Size() - 1) % left.Size()];
				const UInt32 b = left[_corner];
				const UInt32 c = left[(_corner + 1) % left.Size()];
				if (!isLeftTurn(a, b, c)) return false;
				return !DreamSTL::AnyOf(left.begin(), left.end(), [&](UInt32 _point)
				{
					return _point != a && _point != b && _point != c && isLeftTurn(a, b, _point) && isLeftTurn(b, c, _point) && isLeftTurn(c, a, _point);
				});
			};

			while (left.Size() > 3)
			{
				// If the polygon crosses itself or has no area there may be nothing to cut. Then any corner will do.
				UInt32 corner = 1;
				for (UInt32 i = 0; i < left.Size(); i++)
				{
					if (canCut((i + 1) % left.Size()))
					{
						corner = (i + 1) % left.Size();
						break;
					}
				}
				_outCorners.Add(left[(corner + left.Size() - 1) % left.Size()]);
				_outCorners.Add(left[corner]);
				_outCorners.Add(left[(corner + 1) % left.Size()]);
				left.RemoveAt(corner);
			}
			for (UInt32 point : left) _outCorners.Add(point);
		}
	}

	void MeshBuilder::AddPolygon(const Array<Corner>& _corners)
	{
		// Two corners are a line.
		if (_corners.Size() < 3) return;

		points.Clear();
		vertices.Clear();
		for (const Corner& corner : _corners)
		{
			points.Add(corner.vertex.position);
			vertices.Add(AddVertex(corner));
		}

		Triangulate(points, triangles);
		for (UInt32 i = 0; i < triangles.Size(); i += 3)
		{
			mesh.indices.Add(vertices[triangles[i]]);
			mesh.indices.Add(vertices[triangles[i + 2]]);
			mesh.indices.Add(vertices[triangles[i + 1]]);
		}
	}

	UInt32 MeshBuilder::AddVertex(const Corner& _corner)
	{
		UInt32& last = lastVertexOfPoint.Emplace(_corner.point, UINT32_MAX).iterator->GetValue();
		for (UInt32 i = last; i != UINT32_MAX; i = previousVertex[i])
		{
			if (mesh.vertices[i].normal == _corner.vertex.normal && mesh.vertices[i].texCoord == _corner.vertex.texCoord) return i;
		}

		previousVertex.Add(last);
		last = static_cast<UInt32>(mesh.vertices.Size());
		mesh.vertices.Add(_corner.vertex);
		return last;
	}
}
