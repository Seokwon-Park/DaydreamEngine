#include "DaydreamPCH.h"
#include "FbxLoader.h"

#include "FbxFile.h"
#include "ModelUtility.h"

#include <unordered_set>

namespace Daydream
{
	namespace
	{
		// Names are stored as "name\0\1class".
		String GetObjectName(const FbxNode& _object)
		{
			const String& name = _object.GetValue(1).AsString();
			return name.substr(0, name.find('\0'));
		}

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

		// Normals, UVs or materials of a mesh. There may be one per corner, per point, per polygon or for everything.
		class FbxLayer
		{
		public:
			FbxLayer(const FbxNode& _geometry, StringView _layerName, StringView _valuesName, StringView _indicesName)
			{
				const FbxNode& layer = _geometry.Find(_layerName);
				mapping = layer.Find("MappingInformationType").GetValue(0).AsString();
				values = layer.Find(_valuesName).GetValue(0).AsArray<Float64>();
				if (layer.Find("ReferenceInformationType").GetValue(0).AsString() != "Direct")
				{
					indices = layer.Find(_indicesName).GetValue(0).AsArray<Int64>();
				}
			}

			// Returns nullptr if there is no value.
			const Float64* Get(UInt64 _corner, UInt64 _point, UInt64 _polygon, UInt64 _size) const
			{
				Int64 index = 0;
				if (mapping == "ByPolygonVertex") index = _corner;
				else if (mapping == "ByVertice" || mapping == "ByVertex") index = _point;
				else if (mapping == "ByPolygon") index = _polygon;
				else if (mapping != "AllSame") return nullptr;

				if (!indices.empty())
				{
					if (index >= static_cast<Int64>(indices.size())) return nullptr;
					index = indices[index];
				}
				if (index < 0 || static_cast<UInt64>(index) >= values.size() / _size) return nullptr;
				return &values[index * _size];
			}

		private:
			String mapping;
			Array<Float64> values;
			Array<Int64> indices;
		};

		class FbxReader
		{
		public:
			FbxReader(const Path& _filePath) : filePath(_filePath), directory(_filePath.GetParentPath()) {}

			Shared<ModelData> Read()
			{
				String bytes;
				if (!ModelUtility::ReadFile(filePath, bytes)) return Fail("can't open the file");

				String error;
				if (!FbxFile::Parse(bytes, root, error)) return Fail(error);

				ReadObjects();
				ReadMaterials();
				if (!ReadScene()) return nullptr;
				return model;
			}

		private:
			struct Connection
			{
				const FbxNode* object = nullptr;
				String property; // Empty if it is connected to the object itself
			};

			// The part of a geometry that has one material
			struct MeshPart
			{
				Int32 meshIndex = -1;
				Int64 materialSlot = 0; // Which of the materials of the node
			};

			std::nullptr_t Fail(const String& _message)
			{
				DAYDREAM_CORE_ERROR("[FBX] {}: {}", filePath.ToGenericString(), _message);
				return nullptr;
			}

			void Warn(const String& _message)
			{
				DAYDREAM_CORE_WARN("[FBX] {}: {}", filePath.ToGenericString(), _message);
			}

			// Objects are stored in a flat list. Connections say which belongs to which.
			void ReadObjects()
			{
				HashMap<Int64, const FbxNode*> objects;
				bool hasSkin = false, hasAnimation = false;
				for (const FbxNode& object : root.Find("Objects").children)
				{
					objects[GetId(object)] = &object;
					hasSkin |= object.name == "Deformer";
					hasAnimation |= object.name == "AnimationCurve";
				}
				if (hasSkin) Warn("skins and blend shapes are ignored");
				if (hasAnimation) Warn("animations are ignored");

				for (const FbxNode& connection : root.Find("Connections").children)
				{
					auto object = objects.find(connection.GetValue(1).integer);
					if (object == objects.end()) continue;
					connections[connection.GetValue(2).integer].push_back({ object->second, connection.GetValue(3).AsString() });
				}
			}

			static Int64 GetId(const FbxNode& _object) { return _object.GetValue(0).integer; }

			Array<const FbxNode*> GetConnected(Int64 _id, StringView _type) const
			{
				Array<const FbxNode*> result;
				auto found = connections.find(_id);
				if (found == connections.end()) return result;
				for (const Connection& connection : found->second)
				{
					if (connection.object->name == _type && connection.property.empty()) result.push_back(connection.object);
				}
				return result;
			}

			static const FbxNode& GetProperty(const FbxNode& _object, StringView _name)
			{
				for (const FbxNode& property : _object.Find("Properties70").children)
				{
					if (property.GetValue(0).AsString() == _name) return property;
				}
				static const FbxNode empty;
				return empty;
			}

			static Vector3 GetVector(const FbxNode& _object, StringView _name, Float32 _default = 0.0f)
			{
				const FbxNode& property = GetProperty(_object, _name);
				if (property.values.size() < 7) return Vector3(_default, _default, _default);
				return Vector3(static_cast<Float32>(property.values[4].number), static_cast<Float32>(property.values[5].number), static_cast<Float32>(property.values[6].number));
			}

			static Int64 GetInteger(const FbxNode& _object, StringView _name, Int64 _default = 0)
			{
				const FbxNode& property = GetProperty(_object, _name);
				return property.values.size() < 5 ? _default : property.values[4].integer;
			}

			String GetTexturePath(const FbxNode& _material, StringView _property)
			{
				auto found = connections.find(GetId(_material));
				if (found == connections.end()) return "";

				for (const Connection& connection : found->second)
				{
					if (connection.property != _property || connection.object->name != "Texture") continue;

					// The path from the file, or else just a file of that name next to the model
					const String& name = connection.object->Find("RelativeFilename").GetValue(0).AsString();
					const std::filesystem::path relative(std::u8string(name.begin(), name.end()));
					for (const std::filesystem::path& candidate : { relative, relative.filename() })
					{
						std::error_code error;
						const std::filesystem::path real = std::filesystem::canonical(directory / Path(candidate), error);
						if (candidate.empty() || error) continue;

						// Assets are looked up by path with upper and lower case as on the disk.
						const std::filesystem::path realRelative = std::filesystem::relative(real, directory, error);
						return (directory / Path(error ? candidate : realRelative)).ToGenericString();
					}
					Warn("can't find the texture " + name + " of material " + GetObjectName(_material));
				}
				return "";
			}

			void ReadMaterials()
			{
				for (const FbxNode& object : root.Find("Objects").children)
				{
					if (object.name != "Material") continue;

					MaterialData material;
					material.name = GetObjectName(object);
					material.albedoMapPath = GetTexturePath(object, "DiffuseColor");
					material.normalMapPath = GetTexturePath(object, "NormalMap");
					material.diffuseColor = GetVector(object, "DiffuseColor", 0.8f);
					materialIndices[GetId(object)] = static_cast<Int32>(model->materials.size());
					model->materials.push_back(std::move(material));
				}
			}

			bool ReadGeometry(const FbxNode& _geometry, const String& _nodeName, Array<MeshPart>& _outParts)
			{
				String name = GetObjectName(_geometry);
				if (name.empty()) name = _nodeName;

				const Array<Float64> points = _geometry.Find("Vertices").GetValue(0).AsArray<Float64>();
				const Array<Int64> corners = _geometry.Find("PolygonVertexIndex").GetValue(0).AsArray<Int64>();
				const FbxLayer normals(_geometry, "LayerElementNormal", "Normals", "NormalsIndex");
				const FbxLayer uvs(_geometry, "LayerElementUV", "UV", "UVIndex");
				const FbxLayer materials(_geometry, "LayerElementMaterial", "Materials", "");

				// Corners of the same part with the same point, normal and UV share a vertex.
				// The vertices made from each point form a list.
				struct PointVertex
				{
					UInt32 part;
					UInt32 vertex;
					UInt32 next;
				};
				Array<PointVertex> pointVertices;
				Array<UInt32> firstPointVertex(points.size() / 3, UINT32_MAX);

				Array<MeshData> meshes;
				HashMap<Int64, UInt32> partOfSlot;

				Array<Vector3> polygonPoints;
				Array<UInt32> polygonVertices;
				Array<UInt32> triangles;

				UInt64 polygonIndex = 0;
				UInt64 polygonStart = 0;
				for (UInt64 end = 0; end < corners.size(); end++)
				{
					// The last corner of each polygon is stored as -index - 1.
					if (corners[end] >= 0) continue;

					const Float64* slotValue = materials.Get(polygonStart, 0, polygonIndex, 1);
					const Int64 slot = slotValue == nullptr ? 0 : static_cast<Int64>(*slotValue);
					const auto [found, isNew] = partOfSlot.try_emplace(slot, static_cast<UInt32>(meshes.size()));
					const UInt32 part = found->second;
					if (isNew)
					{
						meshes.emplace_back().name = part == 0 ? name : name + "-" + std::to_string(part);
						_outParts.push_back({ -1, slot });
					}
					MeshData& mesh = meshes[part];

					polygonPoints.clear();
					polygonVertices.clear();
					for (UInt64 corner = polygonStart; corner <= end; corner++)
					{
						const UInt64 point = corner == end ? -(corners[corner] + 1) : corners[corner];
						if (point >= firstPointVertex.size())
						{
							Fail("mesh " + name + " has a bad index");
							return false;
						}

						Vertex vertex{};
						const Vector3 position(static_cast<Float32>(points[point * 3]), static_cast<Float32>(points[point * 3 + 1]), static_cast<Float32>(points[point * 3 + 2]));
						vertex.position = ModelUtility::ToLeftHanded(position);
						if (const Float64* normal = normals.Get(corner, point, polygonIndex, 3))
						{
							vertex.normal = ModelUtility::ToLeftHanded(Vector3(static_cast<Float32>(normal[0]), static_cast<Float32>(normal[1]), static_cast<Float32>(normal[2])));
						}
						if (const Float64* uv = uvs.Get(corner, point, polygonIndex, 2))
						{
							// v starts at the bottom in FBX and at the top in the engine.
							vertex.texCoord = Vector2(static_cast<Float32>(uv[0]), static_cast<Float32>(1.0 - uv[1]));
						}

						UInt32 current = firstPointVertex[point];
						while (current != UINT32_MAX)
						{
							const PointVertex& other = pointVertices[current];
							if (other.part == part && mesh.vertices[other.vertex].normal == vertex.normal && mesh.vertices[other.vertex].texCoord == vertex.texCoord) break;
							current = other.next;
						}
						if (current == UINT32_MAX)
						{
							current = static_cast<UInt32>(pointVertices.size());
							pointVertices.push_back({ part, static_cast<UInt32>(mesh.vertices.size()), firstPointVertex[point] });
							firstPointVertex[point] = current;
							mesh.vertices.push_back(vertex);
						}

						polygonPoints.push_back(position);
						polygonVertices.push_back(pointVertices[current].vertex);
					}

					// Two corners are a line.
					if (polygonPoints.size() >= 3)
					{
						Triangulate(polygonPoints, triangles);
						for (UInt64 i = 0; i < triangles.size(); i += 3)
						{
							mesh.indices.push_back(polygonVertices[triangles[i]]);
							mesh.indices.push_back(polygonVertices[triangles[i + 2]]);
							mesh.indices.push_back(polygonVertices[triangles[i + 1]]);
						}
					}
					polygonStart = end + 1;
					polygonIndex++;
				}

				if (polygonStart != corners.size())
				{
					Fail("mesh " + name + " has an incomplete polygon");
					return false;
				}

				for (UInt64 i = 0; i < meshes.size(); i++)
				{
					_outParts[i].meshIndex = static_cast<Int32>(model->meshes.size());
					model->meshes.push_back(std::move(meshes[i]));
				}
				return true;
			}

			// _order is the number FBX uses. XYZ turns around x first.
			static Matrix4x4 CreateRotation(const Vector3& _degrees, Int64 _order = 0)
			{
				const Matrix4x4 axes[3] =
				{
					Matrix4x4::CreateRotation(Quaternion(Math::DegreeToRadian(Vector3(_degrees.x, 0.0f, 0.0f)))),
					Matrix4x4::CreateRotation(Quaternion(Math::DegreeToRadian(Vector3(0.0f, _degrees.y, 0.0f)))),
					Matrix4x4::CreateRotation(Quaternion(Math::DegreeToRadian(Vector3(0.0f, 0.0f, _degrees.z)))),
				};
				static constexpr UInt32 orders[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 2, 0 }, { 1, 0, 2 }, { 2, 0, 1 }, { 2, 1, 0 } };
				const UInt32* order = orders[_order >= 0 && _order < 6 ? _order : 0];
				return axes[order[0]] * axes[order[1]] * axes[order[2]];
			}

			Matrix4x4 ReadLocalMatrix(const FbxNode& _node)
			{
				// Without RotationActive only the plain rotation counts.
				const bool isRotationActive = GetInteger(_node, "RotationActive") != 0;
				const Int64 order = isRotationActive ? GetInteger(_node, "RotationOrder") : 0;
				if (order < 0 || order > 5) Warn("the rotation order of node " + GetObjectName(_node) + " is not supported");
				if (GetInteger(_node, "InheritType") == 2) Warn("node " + GetObjectName(_node) + " should not take the scale of its parent, but does");

				const Matrix4x4 preRotation = CreateRotation(isRotationActive ? GetVector(_node, "PreRotation") : Vector3());
				const Matrix4x4 postRotation = CreateRotation(isRotationActive ? GetVector(_node, "PostRotation") : Vector3());
				const Vector3 rotationPivot = GetVector(_node, "RotationPivot");
				const Vector3 scalingPivot = GetVector(_node, "ScalingPivot");

				// Scale and rotation each happen around their own point. PostRotation counts backwards.
				return Matrix4x4::CreateTranslation(-scalingPivot)
					* Matrix4x4::CreateScale(GetVector(_node, "Lcl Scaling", 1.0f))
					* Matrix4x4::CreateTranslation(scalingPivot + GetVector(_node, "ScalingOffset") - rotationPivot)
					* Matrix4x4::Transposed(postRotation)
					* CreateRotation(GetVector(_node, "Lcl Rotation"), order)
					* preRotation
					* Matrix4x4::CreateTranslation(rotationPivot + GetVector(_node, "RotationOffset") + GetVector(_node, "Lcl Translation"));
			}

			// Moves only the mesh of a node, not its children.
			static Matrix4x4 ReadGeometricMatrix(const FbxNode& _node)
			{
				return Matrix4x4::CreateScale(GetVector(_node, "GeometricScaling", 1.0f))
					* CreateRotation(GetVector(_node, "GeometricRotation"))
					* Matrix4x4::CreateTranslation(GetVector(_node, "GeometricTranslation"));
			}

			// Turns the axes the file uses into x right, y up, z to the front.
			Matrix4x4 ReadAxisMatrix()
			{
				const FbxNode& settings = root.Find("GlobalSettings");
				const Int64 axes[3] = { GetInteger(settings, "CoordAxis", 0), GetInteger(settings, "UpAxis", 1), GetInteger(settings, "FrontAxis", 2) };
				const Int64 signs[3] = { GetInteger(settings, "CoordAxisSign", 1), GetInteger(settings, "UpAxisSign", 1), GetInteger(settings, "FrontAxisSign", 1) };

				Float32 values[16] = {};
				values[15] = 1.0f;
				UInt32 usedAxes = 0;
				for (UInt32 i = 0; i < 3; i++)
				{
					if (axes[i] < 0 || axes[i] > 2) continue;
					values[axes[i] * 4 + i] = signs[i] < 0 ? -1.0f : 1.0f;
					usedAxes |= 1 << axes[i];
				}
				if (usedAxes != 7)
				{
					Warn("the axes are broken, using y up");
					return Matrix4x4();
				}
				return Matrix4x4(values);
			}

			bool ReadScene()
			{
				const Array<const FbxNode*> roots = GetConnected(0, "Model");
				const Matrix4x4 axisMatrix = ReadAxisMatrix();
				if (roots.size() == 1 && axisMatrix.IsIdentity()) return ReadNode(*roots[0], model->rootNode);

				model->rootNode.name = filePath.GetFileNameWithoutExt();
				model->rootNode.transform = Transform::Decompose(ModelUtility::ToLeftHanded(axisMatrix));
				return ReadChildren(roots, model->rootNode);
			}

			bool ReadChildren(const Array<const FbxNode*>& _nodes, NodeData& _outParent)
			{
				for (const FbxNode* node : _nodes)
				{
					if (!ReadNode(*node, _outParent.children.emplace_back())) return false;
				}
				return true;
			}

			bool ReadNode(const FbxNode& _node, NodeData& _outNode)
			{
				// Each node has one parent, so seeing one twice means the file has a loop.
				const Int64 id = GetId(_node);
				if (!readNodes.insert(id).second)
				{
					Fail("the node tree is broken");
					return false;
				}

				const Matrix4x4 localMatrix = ReadLocalMatrix(_node);
				const Array<const FbxNode*> children = GetConnected(id, "Model");
				const Array<const FbxNode*> geometries = GetConnected(id, "Geometry");

				// A node that does nothing but hold one child is left out.
				if (geometries.empty() && localMatrix.IsIdentity() && children.size() == 1) return ReadNode(*children[0], _outNode);

				_outNode.name = GetObjectName(_node);
				_outNode.transform = Transform::Decompose(ModelUtility::ToLeftHanded(localMatrix));

				for (const FbxNode* geometry : geometries)
				{
					if (!AddGeometry(_node, *geometry, _outNode)) return false;
				}
				return ReadChildren(children, _outNode);
			}

			bool AddGeometry(const FbxNode& _node, const FbxNode& _geometry, NodeData& _outNode)
			{
				if (_geometry.GetValue(2).AsString() != "Mesh")
				{
					Warn("node " + _outNode.name + " has a " + _geometry.GetValue(2).AsString() + ", only polygon meshes are supported");
					return true;
				}

				// Several nodes can share one geometry.
				auto [parts, isNew] = geometryParts.try_emplace(GetId(_geometry));
				if (isNew && !ReadGeometry(_geometry, _outNode.name, parts->second)) return false;

				const Array<const FbxNode*> materials = GetConnected(GetId(_node), "Material");
				auto setMesh = [&](NodeData& _target, const MeshPart& _part)
				{
					_target.meshIndex = _part.meshIndex;
					if (_part.materialSlot >= 0 && _part.materialSlot < static_cast<Int64>(materials.size()))
					{
						_target.materialIndex = materialIndices[GetId(*materials[_part.materialSlot])];
					}
				};

				const Matrix4x4 geometricMatrix = ReadGeometricMatrix(_node);
				if (parts->second.size() == 1 && geometricMatrix.IsIdentity() && _outNode.meshIndex == -1)
				{
					setMesh(_outNode, parts->second[0]);
					return true;
				}

				// A node holds one mesh and moves its children too, so the other cases need child nodes.
				for (const MeshPart& part : parts->second)
				{
					NodeData& child = _outNode.children.emplace_back();
					child.name = _outNode.name + "_Mesh_" + std::to_string(_outNode.children.size() - 1);
					child.transform = Transform::Decompose(ModelUtility::ToLeftHanded(geometricMatrix));
					setMesh(child, part);
				}
				return true;
			}

			Path filePath;
			Path directory;
			FbxNode root;
			HashMap<Int64, Array<Connection>> connections; // What is connected to each object. The scene is 0
			HashMap<Int64, Int32> materialIndices;
			HashMap<Int64, Array<MeshPart>> geometryParts;
			std::unordered_set<Int64> readNodes;
			Shared<ModelData> model = MakeShared<ModelData>();
		};
	}

	Shared<ModelData> FbxLoader::LoadFromFile(const Path& _filePath)
	{
		return FbxReader(_filePath).Read();
	}
}
