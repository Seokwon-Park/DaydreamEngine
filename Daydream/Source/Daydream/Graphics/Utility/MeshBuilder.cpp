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
			_outCorners.clear();

			Vector3 normal;
			for (UInt64 i = 1; i + 1 < _points.size(); i++)
			{
				normal += Vector3::Cross(_points[i] - _points[0], _points[i + 1] - _points[0]);
			}

			Array<UInt32> left(_points.size());
			for (UInt32 i = 0; i < left.size(); i++) left[i] = i;

			auto isLeftTurn = [&](UInt32 _a, UInt32 _b, UInt32 _c)
			{
				return Vector3::Dot(Vector3::Cross(_points[_b] - _points[_a], _points[_c] - _points[_b]), normal) > 0.0f;
			};
			auto canCut = [&](UInt64 _corner)
			{
				const UInt32 a = left[(_corner + left.size() - 1) % left.size()];
				const UInt32 b = left[_corner];
				const UInt32 c = left[(_corner + 1) % left.size()];
				if (!isLeftTurn(a, b, c)) return false;
				return std::none_of(left.begin(), left.end(), [&](UInt32 _point)
				{
					return _point != a && _point != b && _point != c && isLeftTurn(a, b, _point) && isLeftTurn(b, c, _point) && isLeftTurn(c, a, _point);
				});
			};

			while (left.size() > 3)
			{
				// If the polygon crosses itself or has no area there may be nothing to cut. Then any corner will do.
				UInt64 corner = 1;
				for (UInt64 i = 0; i < left.size(); i++)
				{
					if (canCut((i + 1) % left.size()))
					{
						corner = (i + 1) % left.size();
						break;
					}
				}
				_outCorners.insert(_outCorners.end(), { left[(corner + left.size() - 1) % left.size()], left[corner], left[(corner + 1) % left.size()] });
				left.erase(left.begin() + corner);
			}
			_outCorners.insert(_outCorners.end(), left.begin(), left.end());
		}
	}

	void MeshBuilder::AddPolygon(const Array<Corner>& _corners)
	{
		// Two corners are a line.
		if (_corners.size() < 3) return;

		points.clear();
		vertices.clear();
		for (const Corner& corner : _corners)
		{
			points.push_back(corner.vertex.position);
			vertices.push_back(AddVertex(corner));
		}

		Triangulate(points, triangles);
		for (UInt64 i = 0; i < triangles.size(); i += 3)
		{
			mesh.indices.push_back(vertices[triangles[i]]);
			mesh.indices.push_back(vertices[triangles[i + 2]]);
			mesh.indices.push_back(vertices[triangles[i + 1]]);
		}
	}

	UInt32 MeshBuilder::AddVertex(const Corner& _corner)
	{
		UInt32& last = lastVertexOfPoint.try_emplace(_corner.point, UINT32_MAX).first->second;
		for (UInt32 i = last; i != UINT32_MAX; i = previousVertex[i])
		{
			if (mesh.vertices[i].normal == _corner.vertex.normal && mesh.vertices[i].texCoord == _corner.vertex.texCoord) return i;
		}

		previousVertex.push_back(last);
		last = static_cast<UInt32>(mesh.vertices.size());
		mesh.vertices.push_back(_corner.vertex);
		return last;
	}
}
