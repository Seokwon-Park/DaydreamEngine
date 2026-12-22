#pragma once

#include "Daydream/Graphics/Resources/Mesh.h"

namespace Daydream
{
	// Makes a mesh from polygons whose corners share points but may have their own normals and UVs.
	class MeshBuilder
	{
	public:
		struct Corner
		{
			UInt32 point = 0; // Corners with the same point have the same position
			Vertex vertex;
		};

		// Corners with the same point, normal and UV get the same vertex.
		// They come in the order of the file, counterclockwise from the front, and are reversed here.
		// The vertices must be left-handed already.
		void AddPolygon(const Array<Corner>& _corners);

		MeshData mesh;

	private:
		UInt32 AddVertex(const Corner& _corner);

		// The vertices of each point form a list that ends with UINT32_MAX.
		HashMap<UInt32, UInt32> lastVertexOfPoint;
		Array<UInt32> previousVertex;

		// Only here to be reused
		Array<Vector3> points;
		Array<UInt32> vertices;
		Array<UInt32> triangles;
	};
}
