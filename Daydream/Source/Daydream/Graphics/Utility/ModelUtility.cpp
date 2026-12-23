#include "DaydreamPCH.h"
#include "ModelUtility.h"

namespace Daydream
{
	namespace
	{
		bool IsZero(const Vector3& _vector) { return Vector3::Dot(_vector, _vector) == 0.0f; }

		void FillNormals(MeshData& _mesh)
		{
			if (std::none_of(_mesh.vertices.begin(), _mesh.vertices.end(), [](const Vertex& _vertex) { return IsZero(_vertex.normal); })) return;

			Array<Vector3> sums(_mesh.vertices.Size());
			for (UInt32 i = 0; i < _mesh.indices.Size(); i += 3)
			{
				const UInt32* corners = &_mesh.indices[i];
				const Vector3& position = _mesh.vertices[corners[0]].position;

				// As long as the triangle is big, so bigger triangles count more.
				const Vector3 normal = Vector3::Cross(_mesh.vertices[corners[1]].position - position, _mesh.vertices[corners[2]].position - position);
				for (UInt32 j = 0; j < 3; j++) sums[corners[j]] += normal;
			}

			for (UInt32 i = 0; i < _mesh.vertices.Size(); i++)
			{
				if (!IsZero(_mesh.vertices[i].normal)) continue;
				_mesh.vertices[i].normal = IsZero(sums[i]) ? Vector3(0.0f, 1.0f, 0.0f) : sums[i].Normalized();
			}
		}

		// A tangent points to where u grows. Shaders normalize it, so it must not be zero.
		void FillTangents(MeshData& _mesh)
		{
			if (std::none_of(_mesh.vertices.begin(), _mesh.vertices.end(), [](const Vertex& _vertex) { return IsZero(_vertex.tangent); })) return;

			Array<Vector3> sums(_mesh.vertices.Size());
			for (UInt32 i = 0; i < _mesh.indices.Size(); i += 3)
			{
				const UInt32* corners = &_mesh.indices[i];
				const Vertex& a = _mesh.vertices[corners[0]];
				const Vertex& b = _mesh.vertices[corners[1]];
				const Vertex& c = _mesh.vertices[corners[2]];

				const Vector2 uvB = b.texCoord - a.texCoord;
				const Vector2 uvC = c.texCoord - a.texCoord;
				const Float32 uvArea = uvB.x * uvC.y - uvC.x * uvB.y;
				const Vector3 tangent = ((b.position - a.position) * uvC.y - (c.position - a.position) * uvB.y) * (uvArea < 0.0f ? -1.0f : 1.0f);
				if (uvArea == 0.0f || IsZero(tangent)) continue;
				for (UInt32 j = 0; j < 3; j++) sums[corners[j]] += tangent.Normalized();
			}

			for (UInt32 i = 0; i < _mesh.vertices.Size(); i++)
			{
				Vertex& vertex = _mesh.vertices[i];
				if (!IsZero(vertex.tangent)) continue;

				Vector3 tangent = sums[i] - vertex.normal * Vector3::Dot(sums[i], vertex.normal);
				if (tangent.Length() < 1e-3f)
				{
					// No usable UVs here: any direction along the surface will do.
					const Vector3 other = std::abs(vertex.normal.x) < 0.9f ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
					tangent = Vector3::Cross(other, vertex.normal);
				}
				vertex.tangent = tangent.Normalized();
			}
		}

		// Returns false if a mesh has no material.
		bool HasAllMaterials(const NodeData& _node, Int32 _materialCount)
		{
			if (_node.meshIndex != -1 && (_node.materialIndex < 0 || _node.materialIndex >= _materialCount)) return false;
			return std::all_of(_node.children.begin(), _node.children.end(), [&](const NodeData& _child) { return HasAllMaterials(_child, _materialCount); });
		}

		void SetMissingMaterials(NodeData& _node, Int32 _defaultMaterial)
		{
			if (_node.meshIndex != -1 && (_node.materialIndex < 0 || _node.materialIndex >= _defaultMaterial)) _node.materialIndex = _defaultMaterial;
			for (NodeData& child : _node.children) SetMissingMaterials(child, _defaultMaterial);
		}
	}

	bool ModelUtility::ReadFile(const Path& _path, String& _outBytes)
	{
		// Paths from broken files can be anything, so this must not throw.
		std::error_code error;
		if (!std::filesystem::is_regular_file(_path, error)) return false;
		const UInt64 size = std::filesystem::file_size(_path, error);
		if (error) return false;

		if (size >= String::InvalidIndex) return false;

		_outBytes.Resize(static_cast<UInt32>(size));
		FileReader reader(_path);
		if (!reader.IsOpened()) return false;
		reader.Read(_outBytes.Data(), _outBytes.Size());
		return true;
	}

	Path ModelUtility::ToPath(const String& _name)
	{
		try
		{
			return Path(std::filesystem::path(std::u8string(_name.begin(), _name.end())));
		}
		catch (const std::system_error&)
		{
		}

		try
		{
			return Path(_name);
		}
		catch (const std::system_error&)
		{
			return Path();
		}
	}

	String ModelUtility::FindTexture(const Path& _directory, const String& _name)
	{
		if (_name.IsEmpty()) return "";

		// Paths throw if a name can't be converted.
		try
		{
			const std::filesystem::path name = ToPath(_name);
			const std::filesystem::path directory = _directory.IsEmpty() ? Path(".") : _directory;
			for (const std::filesystem::path& candidate : { name, name.filename() })
			{
				if (!std::filesystem::is_regular_file(directory / candidate)) continue;

				// Assets are looked up by path, with upper and lower case as on the disk.
				// There is no relative path to another drive.
				const std::filesystem::path relative = std::filesystem::relative(std::filesystem::canonical(directory / candidate), directory);
				if (!relative.empty()) return (_directory / Path(relative)).ToGenericString();
			}
		}
		catch (const std::system_error&)
		{
		}
		return "";
	}

	Matrix4x4 ModelUtility::ToLeftHanded(const Matrix4x4& _matrix)
	{
		// Negating z before and after leaves the z-to-z value as it was.
		Matrix4x4 result = _matrix;
		for (UInt32 i = 0; i < 4; i++)
		{
			if (i == 2) continue;
			result[i][2] = -result[i][2];
			result[2][i] = -result[2][i];
		}
		return result;
	}

	void ModelUtility::FillMissing(ModelData& _model)
	{
		HashMap<String, UInt32> nameCounts;
		for (MeshData& mesh : _model.meshes)
		{
			FillNormals(mesh);
			FillTangents(mesh);

			// .ddmeta files find meshes by name.
			const String name = mesh.name;
			while (nameCounts[mesh.name]++ > 0) mesh.name = name + "_" + ToString(nameCounts[name]);
		}

		const Int32 materialCount = static_cast<Int32>(_model.materials.Size());
		if (!HasAllMaterials(_model.rootNode, materialCount))
		{
			MaterialData material;
			material.name = "DefaultMaterial";
			_model.materials.Add(std::move(material));
			SetMissingMaterials(_model.rootNode, materialCount);
		}
	}
}
