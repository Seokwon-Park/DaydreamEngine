#include "DaydreamPCH.h"
#include "GltfLoader.h"

#include "Base/IO/Json.h"

#include <charconv>

namespace Daydream
{
	namespace
	{
		// glTF is right-handed with counterclockwise front faces, the engine left-handed with
		// clockwise ones. So z is negated everywhere and the corners of each triangle are reversed.
		// UVs start at the top left in both.
		Vector3 ToLeftHanded(const Float32* _xyz) { return Vector3(_xyz[0], _xyz[1], -_xyz[2]); }

		// glTF names files in UTF-8 and writes some characters as %20.
		Path DecodeUri(const String& _uri)
		{
			std::u8string decoded;
			for (UInt64 i = 0; i < _uri.size(); i++)
			{
				UInt32 code = 0;
				const char* hex = _uri.data() + i + 1;
				if (_uri[i] == '%' && i + 2 < _uri.size() && std::from_chars(hex, hex + 2, code, 16).ptr == hex + 2)
				{
					decoded += static_cast<char8_t>(code);
					i += 2;
				}
				else
				{
					decoded += static_cast<char8_t>(_uri[i]);
				}
			}
			return Path(std::filesystem::path(decoded));
		}

		bool ReadFile(const Path& _path, String& _outBytes)
		{
			if (!FileSystem::IsFile(_path)) return false;
			_outBytes.resize(std::filesystem::file_size(_path));
			FileReader reader(_path);
			if (!reader.IsOpened()) return false;
			reader.Read(_outBytes.data(), _outBytes.size());
			return true;
		}

		class GltfReader
		{
		public:
			GltfReader(const Path& _filePath) : filePath(_filePath), directory(_filePath.GetParentPath()) {}

			Shared<ModelData> Read()
			{
				String text;
				if (!ReadFile(filePath, text)) return Fail("can't open the file");

				String error;
				if (!JsonValue::Parse(text, json, error)) return Fail(error);

				if (!json.Find("asset").Find("version").AsString().starts_with("2.")) return Fail("only glTF 2.0 is supported");
				if (json.Find("extensionsRequired").GetSize() > 0)
				{
					return Fail("needs the extension " + json.Find("extensionsRequired").At(0).AsString());
				}
				if (json.Has("skins") || json.Has("animations")) Warn("skins and animations are ignored");

				if (!ReadBuffers() || !ReadMeshes()) return nullptr;
				ReadMaterials();
				if (!ReadScene()) return nullptr;
				return model;
			}

		private:
			std::nullptr_t Fail(const String& _message)
			{
				DAYDREAM_CORE_ERROR("[glTF] {}: {}", filePath.ToGenericString(), _message);
				return nullptr;
			}

			void Warn(const String& _message)
			{
				DAYDREAM_CORE_WARN("[glTF] {}: {}", filePath.ToGenericString(), _message);
			}

			bool ReadBuffers()
			{
				const JsonValue& jsonBuffers = json.Find("buffers");
				buffers.resize(jsonBuffers.GetSize());
				for (UInt32 i = 0; i < buffers.size(); i++)
				{
					const String& uri = jsonBuffers.At(i).Find("uri").AsString();
					if (uri.empty() || uri.starts_with("data:"))
					{
						Fail("embedded buffers are not supported");
						return false;
					}
					if (!ReadFile(directory / DecodeUri(uri), buffers[i]))
					{
						Fail("can't open " + uri);
						return false;
					}
				}
				return true;
			}

			// Where the values of an accessor are. Everything it covers is inside the buffer.
			struct AccessorView
			{
				const char* data = nullptr;
				UInt32 count = 0;
				UInt32 components = 0; // per element
				UInt32 componentType = 0;
				bool isNormalized = false;
				UInt64 stride = 0;
			};

			static UInt32 GetComponentSize(UInt32 _componentType)
			{
				switch (_componentType)
				{
				case 5120: case 5121: return 1; // Int8, UInt8
				case 5122: case 5123: return 2; // Int16, UInt16
				case 5125: case 5126: return 4; // UInt32, Float32
				default: return 0;
				}
			}

			static UInt32 GetComponentCount(const String& _type)
			{
				if (_type == "SCALAR") return 1;
				if (_type == "VEC2") return 2;
				if (_type == "VEC3") return 3;
				if (_type == "VEC4") return 4;
				return 0;
			}

			bool GetView(UInt32 _accessor, AccessorView& _outView)
			{
				const JsonValue& accessor = json.Find("accessors").At(_accessor);
				const JsonValue& bufferView = json.Find("bufferViews").At(accessor.Find("bufferView").AsUInt(UINT32_MAX));
				const UInt32 buffer = bufferView.Find("buffer").AsUInt(UINT32_MAX);
				if (accessor.Has("sparse") || buffer >= buffers.size())
				{
					Fail("accessor " + std::to_string(_accessor) + " is missing, sparse or has no data");
					return false;
				}

				_outView.count = accessor.Find("count").AsUInt();
				_outView.componentType = accessor.Find("componentType").AsUInt();
				_outView.components = GetComponentCount(accessor.Find("type").AsString());
				_outView.isNormalized = accessor.Find("normalized").AsBool();

				const UInt64 elementSize = static_cast<UInt64>(GetComponentSize(_outView.componentType)) * _outView.components;
				_outView.stride = bufferView.Find("byteStride").AsUInt(static_cast<UInt32>(elementSize));

				const UInt64 viewOffset = bufferView.Find("byteOffset").AsUInt();
				const UInt64 viewLength = bufferView.Find("byteLength").AsUInt();
				const UInt64 offset = accessor.Find("byteOffset").AsUInt();
				const UInt64 length = _outView.count == 0 ? 0 : _outView.stride * (_outView.count - 1) + elementSize;
				if (elementSize == 0 || _outView.stride < elementSize ||
					offset + length > viewLength || viewOffset + viewLength > buffers[buffer].size())
				{
					Fail("accessor " + std::to_string(_accessor) + " has a bad type or is outside its buffer");
					return false;
				}

				_outView.data = buffers[buffer].data() + viewOffset + offset;
				return true;
			}

			template<typename T>
			static T ReadValue(const char* _data)
			{
				T value;
				memcpy(&value, _data, sizeof(T));
				return value;
			}

			static Float32 ReadFloat(const AccessorView& _view, const char* _data)
			{
				// Normalized integers stand for 0..1, or -1..1 if signed.
				switch (_view.componentType)
				{
				case 5120: return std::max(ReadValue<Int8>(_data) / 127.0f, -1.0f);
				case 5121: return ReadValue<UInt8>(_data) / 255.0f;
				case 5122: return std::max(ReadValue<Int16>(_data) / 32767.0f, -1.0f);
				case 5123: return ReadValue<UInt16>(_data) / 65535.0f;
				default: return ReadValue<Float32>(_data);
				}
			}

			// Calls _func(vertex, values) for every vertex. Does nothing if the attribute is missing.
			template<typename Func>
			bool ForEachVertex(const JsonValue& _attributes, StringView _name, UInt32 _components, MeshData& _mesh, Func&& _func)
			{
				const JsonValue& accessor = _attributes.Find(_name);
				if (accessor.IsNull()) return true;

				AccessorView view;
				if (!GetView(accessor.AsUInt(UINT32_MAX), view)) return false;
				if (view.count != _mesh.vertices.size() || view.components != _components ||
					(view.componentType != 5126 && !view.isNormalized))
				{
					Fail("mesh " + _mesh.name + " has a bad " + String(_name));
					return false;
				}

				const UInt32 componentSize = GetComponentSize(view.componentType);
				for (UInt32 i = 0; i < view.count; i++)
				{
					Float32 values[4] = {};
					for (UInt32 component = 0; component < _components; component++)
					{
						values[component] = ReadFloat(view, view.data + i * view.stride + component * componentSize);
					}
					_func(_mesh.vertices[i], values);
				}
				return true;
			}

			// A glTF mesh has one primitive per material. Each becomes one MeshData.
			bool ReadMeshes()
			{
				const JsonValue& jsonMeshes = json.Find("meshes");
				meshPrimitives.resize(jsonMeshes.GetSize());

				for (UInt32 i = 0; i < jsonMeshes.GetSize(); i++)
				{
					const JsonValue& primitives = jsonMeshes.At(i).Find("primitives");
					for (UInt32 j = 0; j < primitives.GetSize(); j++)
					{
						// .ddmeta files refer to meshes by name, so changing this breaks them.
						String name = jsonMeshes.At(i).Find("name").AsString();
						if (name.empty()) name = "Mesh_" + std::to_string(i);
						if (primitives.GetSize() > 1) name += "-" + std::to_string(j);

						if (primitives.At(j).Find("mode").AsUInt(4) != 4)
						{
							Warn("mesh " + name + " is not made of triangles, skipped");
							continue;
						}
						if (primitives.At(j).Has("targets")) Warn("morph targets of mesh " + name + " are ignored");

						MeshData mesh;
						mesh.name = name;
						if (!ReadPrimitive(primitives.At(j), mesh)) return false;

						const JsonValue& material = primitives.At(j).Find("material");
						meshPrimitives[i].push_back({ static_cast<Int32>(model->meshes.size()), material.IsNull() ? -1 : static_cast<Int32>(material.AsUInt()) });
						model->meshes.push_back(std::move(mesh));
					}
				}
				return true;
			}

			bool ReadPrimitive(const JsonValue& _primitive, MeshData& _mesh)
			{
				const JsonValue& attributes = _primitive.Find("attributes");

				AccessorView positions;
				if (!GetView(attributes.Find("POSITION").AsUInt(UINT32_MAX), positions)) return false;
				_mesh.vertices.resize(positions.count);

				if (!ForEachVertex(attributes, "POSITION", 3, _mesh, [](Vertex& _vertex, const Float32* _values) { _vertex.position = ToLeftHanded(_values); }) ||
					!ForEachVertex(attributes, "NORMAL", 3, _mesh, [](Vertex& _vertex, const Float32* _values) { _vertex.normal = ToLeftHanded(_values); }) ||
					!ForEachVertex(attributes, "TANGENT", 4, _mesh, [](Vertex& _vertex, const Float32* _values) { _vertex.tangent = ToLeftHanded(_values); }) ||
					!ForEachVertex(attributes, "TEXCOORD_0", 2, _mesh, [](Vertex& _vertex, const Float32* _values) { _vertex.texCoord = Vector2(_values[0], _values[1]); }))
				{
					return false;
				}

				if (!ReadIndices(_primitive.Find("indices"), _mesh)) return false;
				if (!attributes.Has("NORMAL")) ComputeNormals(_mesh);
				return true;
			}

			bool ReadIndices(const JsonValue& _accessor, MeshData& _mesh)
			{
				if (_accessor.IsNull())
				{
					_mesh.indices.resize(_mesh.vertices.size());
					for (UInt32 i = 0; i < _mesh.indices.size(); i++) _mesh.indices[i] = i;
				}
				else
				{
					AccessorView view;
					if (!GetView(_accessor.AsUInt(UINT32_MAX), view)) return false;

					_mesh.indices.resize(view.count);
					for (UInt32 i = 0; i < view.count; i++)
					{
						const char* data = view.data + i * view.stride;
						switch (view.componentType)
						{
						case 5121: _mesh.indices[i] = ReadValue<UInt8>(data); break;
						case 5123: _mesh.indices[i] = ReadValue<UInt16>(data); break;
						case 5125: _mesh.indices[i] = ReadValue<UInt32>(data); break;
						default: _mesh.indices[i] = UINT32_MAX; break;
						}
						if (_mesh.indices[i] >= _mesh.vertices.size())
						{
							Fail("mesh " + _mesh.name + " has a bad index");
							return false;
						}
					}
				}

				if (_mesh.indices.size() % 3 != 0)
				{
					Fail("mesh " + _mesh.name + " has an incomplete triangle");
					return false;
				}
				for (UInt64 i = 0; i < _mesh.indices.size(); i += 3)
				{
					std::swap(_mesh.indices[i + 1], _mesh.indices[i + 2]);
				}
				return true;
			}

			static void ComputeNormals(MeshData& _mesh)
			{
				for (UInt64 i = 0; i < _mesh.indices.size(); i += 3)
				{
					Vertex& a = _mesh.vertices[_mesh.indices[i]];
					Vertex& b = _mesh.vertices[_mesh.indices[i + 1]];
					Vertex& c = _mesh.vertices[_mesh.indices[i + 2]];

					// As long as the triangle is big, so bigger triangles count more.
					const Vector3 normal = Vector3::Cross(b.position - a.position, c.position - a.position);
					a.normal += normal;
					b.normal += normal;
					c.normal += normal;
				}
				for (Vertex& vertex : _mesh.vertices)
				{
					const Float32 length = vertex.normal.Length();
					if (length > 0.0f) vertex.normal /= length;
				}
			}

			String GetTexturePath(const JsonValue& _textureInfo)
			{
				if (_textureInfo.IsNull()) return "";

				const JsonValue& texture = json.Find("textures").At(_textureInfo.Find("index").AsUInt(UINT32_MAX));
				const String& uri = json.Find("images").At(texture.Find("source").AsUInt(UINT32_MAX)).Find("uri").AsString();
				if (uri.empty() || uri.starts_with("data:"))
				{
					Warn("embedded textures are not supported");
					return "";
				}
				return (directory / DecodeUri(uri)).ToGenericString();
			}

			void ReadMaterials()
			{
				const JsonValue& jsonMaterials = json.Find("materials");
				for (UInt32 i = 0; i < jsonMaterials.GetSize(); i++)
				{
					const JsonValue& jsonMaterial = jsonMaterials.At(i);
					const JsonValue& pbr = jsonMaterial.Find("pbrMetallicRoughness");

					MaterialData material;
					material.name = jsonMaterial.Find("name").AsString();
					material.albedoMapPath = GetTexturePath(pbr.Find("baseColorTexture"));
					material.normalMapPath = GetTexturePath(jsonMaterial.Find("normalTexture"));

					// One texture for both: roughness in green, metallic in blue. The shader reads the same channels.
					material.roughnessMapPath = GetTexturePath(pbr.Find("metallicRoughnessTexture"));
					material.metallicMapPath = material.roughnessMapPath;

					material.AOMapPath = GetTexturePath(jsonMaterial.Find("occlusionTexture"));
					// Many exporters put occlusion in the red channel without saying so.
					if (material.AOMapPath.empty()) material.AOMapPath = material.roughnessMapPath;

					const JsonValue& color = pbr.Find("baseColorFactor");
					material.diffuseColor = Vector3(color.At(0).AsFloat(1.0f), color.At(1).AsFloat(1.0f), color.At(2).AsFloat(1.0f));

					model->materials.push_back(std::move(material));
				}
			}

			bool ReadScene()
			{
				const JsonValue& roots = json.Find("scenes").At(json.Find("scene").AsUInt()).Find("nodes");
				isNodeRead.assign(json.Find("nodes").GetSize(), false);

				if (roots.GetSize() == 1) return ReadNode(roots.At(0), model->rootNode);

				model->rootNode.name = filePath.GetFileNameWithoutExt();
				for (UInt32 i = 0; i < roots.GetSize(); i++)
				{
					if (!ReadNode(roots.At(i), model->rootNode.children.emplace_back())) return false;
				}
				return true;
			}

			bool ReadNode(const JsonValue& _index, NodeData& _outNode)
			{
				// Each node has one parent, so seeing one twice means the file has a loop.
				const UInt32 index = _index.AsUInt(UINT32_MAX);
				if (index >= isNodeRead.size() || isNodeRead[index])
				{
					Fail("the node tree is broken");
					return false;
				}
				isNodeRead[index] = true;

				const JsonValue& node = json.Find("nodes").At(index);
				const JsonValue& children = node.Find("children");
				const UInt32 meshIndex = node.Find("mesh").AsUInt(UINT32_MAX);
				const Matrix4x4 localMatrix = ReadLocalMatrix(node);

				// A node that does nothing but hold one child is left out.
				if (!node.Has("mesh") && localMatrix.IsIdentity() && children.GetSize() == 1)
				{
					return ReadNode(children.At(0), _outNode);
				}

				_outNode.name = node.Find("name").AsString();
				_outNode.transform = Transform::Decompose(localMatrix);

				if (meshIndex < meshPrimitives.size())
				{
					const Array<PrimitiveRef>& primitives = meshPrimitives[meshIndex];
					if (primitives.size() == 1)
					{
						_outNode.meshIndex = primitives[0].mesh;
						_outNode.materialIndex = primitives[0].material;
					}
					else
					{
						// A node holds one mesh, so each primitive gets a child of its own.
						for (UInt32 i = 0; i < primitives.size(); i++)
						{
							NodeData& child = _outNode.children.emplace_back();
							child.name = _outNode.name + "_Mesh_" + std::to_string(i);
							child.meshIndex = primitives[i].mesh;
							child.materialIndex = primitives[i].material;
						}
					}
				}

				for (UInt32 i = 0; i < children.GetSize(); i++)
				{
					if (!ReadNode(children.At(i), _outNode.children.emplace_back())) return false;
				}
				return true;
			}

			static Matrix4x4 ReadLocalMatrix(const JsonValue& _node)
			{
				// Columns one after another, for column vectors. In memory that is the same as
				// the engine's rows for row vectors: the translation is in values[12..14].
				Float32 values[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };

				const JsonValue& matrix = _node.Find("matrix");
				if (matrix.GetSize() == 16)
				{
					for (UInt32 i = 0; i < 16; i++) values[i] = matrix.At(i).AsFloat();
				}
				else
				{
					const JsonValue& rotation = _node.Find("rotation");
					const Float32 x = rotation.At(0).AsFloat(), y = rotation.At(1).AsFloat(), z = rotation.At(2).AsFloat(), w = rotation.At(3).AsFloat(1.0f);
					const Float32 axes[3][3] =
					{
						{ 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) },
						{ 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) },
						{ 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) },
					};
					for (UInt32 row = 0; row < 3; row++)
					{
						const Float32 scale = _node.Find("scale").At(row).AsFloat(1.0f);
						for (UInt32 column = 0; column < 3; column++) values[row * 4 + column] = axes[row][column] * scale;
						values[12 + row] = _node.Find("translation").At(row).AsFloat();
					}
				}

				// Negating z before and after leaves the z-to-z value as it was.
				for (UInt32 i = 0; i < 4; i++)
				{
					if (i == 2) continue;
					values[i * 4 + 2] = -values[i * 4 + 2];
					values[2 * 4 + i] = -values[2 * 4 + i];
				}
				return Matrix4x4(values);
			}

			struct PrimitiveRef
			{
				Int32 mesh = -1;
				Int32 material = -1;
			};

			Path filePath;
			Path directory;
			JsonValue json;
			Array<String> buffers;
			Array<Array<PrimitiveRef>> meshPrimitives; // per glTF mesh
			Array<bool> isNodeRead;
			Shared<ModelData> model = MakeShared<ModelData>();
		};
	}

	Shared<ModelData> GltfLoader::LoadFromFile(const Path& _filePath)
	{
		return GltfReader(_filePath).Read();
	}
}
