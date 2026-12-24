#include "DaydreamPCH.h"
#include "ObjLoader.h"

#include "MeshBuilder.h"
#include "ModelUtility.h"

#include <charconv>

namespace Daydream
{
	namespace
	{
		constexpr StringView spaces = " \t\r\v\f";

		void SkipSpaces(StringView& _text)
		{
			_text = _text.Substring(Math::Min(_text.FindNotAnyOf(spaces), _text.Size()));
		}

		// Takes the next word off the front. Empty at the end of the line
		StringView TakeWord(StringView& _text)
		{
			SkipSpaces(_text);
			const StringView word = _text.Substring(0, _text.FindAnyOf(spaces));
			_text = _text.Substring(word.Size());
			return word;
		}

		// Names can have spaces in them, so they go to the end of the line.
		String TakeRest(StringView _text)
		{
			SkipSpaces(_text);
			return _text.Substring(0, _text.FindLastNotAnyOf(spaces) + 1); // InvalidIndex + 1 is 0
		}

		bool ParseFloat(StringView _word, Float32& _outValue)
		{
			if (_word.StartsWith("+")) _word = _word.Substring(1);
			const char* end = _word.Data() + _word.Size();
			const auto [parsedEnd, error] = std::from_chars(_word.Data(), end, _outValue);

			// Too small for a float is fine, that's zero.
			if (error == std::errc::result_out_of_range && _word.FindAnyOf("eE") != StringView::InvalidIndex && _word.Find("-", 1) != StringView::InvalidIndex) _outValue = 0.0f;
			else if (error != std::errc()) return false;
			return parsedEnd == end && std::isfinite(_outValue);
		}

		// OBJ and MTL files: one statement per line, a keyword and then its values
		class StatementReader
		{
		public:
			explicit StatementReader(StringView _text) : text(_text)
			{
				if (text.StartsWith("\xEF\xBB\xBF")) text = text.Substring(3); // UTF-8 BOM
			}

			// Skips empty lines and comments. Returns false at the end of the file.
			bool Next(StringView& _outKeyword, StringView& _outValues)
			{
				while (!text.IsEmpty())
				{
					_outValues = TakeLine();
					_outKeyword = TakeWord(_outValues);
					if (!_outKeyword.IsEmpty() && !_outKeyword.StartsWith("#")) return true;
				}
				return false;
			}

			UInt32 GetLine() const { return line; }

		private:
			StringView TakeLine()
			{
				StringView result = TakeRawLine();
				if (!result.EndsWith("\\")) return result;

				// A backslash at the end means that the next line belongs to this one.
				joined.Clear();
				while (result.EndsWith("\\"))
				{
					joined += result.Substring(0, result.Size() - 1);
					joined += ' ';
					result = TakeRawLine();
				}
				joined += result;
				return joined;
			}

			StringView TakeRawLine()
			{
				line++;
				StringView result = text.Substring(0, text.Find("\n"));
				text = text.Substring(Math::Min(result.Size() + 1, text.Size()));
				if (result.EndsWith("\r")) result = result.Left(result.Size() - 1);
				return result;
			}

			StringView text;
			String joined;
			UInt32 line = 0;
		};

		class ObjReader
		{
		public:
			ObjReader(const Path& _filePath) : filePath(_filePath), directory(_filePath.GetParentPath()) {}

			SharedPtr<ModelData> Read()
			{
				String text;
				if (!FileSystem::ReadWholeFile(filePath, text)) return Fail("can't open the file");
				if (!ReadStatements(text)) return nullptr;

				BuildModel();
				if (model->meshes.IsEmpty()) return Fail("there are no polygons in it");
				return model;
			}

		private:
			// The polygons of an object that have the same material
			struct ObjectPart
			{
				String materialName;
				MeshBuilder builder;
			};

			struct Object
			{
				String name;
				Array<ObjectPart> parts;
			};

			std::nullptr_t Fail(const String& _message)
			{
				DAYDREAM_CORE_ERROR("[OBJ] {}: {}", filePath.ToString(), _message);
				return nullptr;
			}

			void Warn(const String& _message)
			{
				DAYDREAM_CORE_WARN("[OBJ] {}: {}", filePath.ToString(), _message);
			}

			bool ReadStatements(const String& _text)
			{
				// Groups are used for objects in files without any.
				const bool hasObjects = _text.StartsWith("o ") || _text.Contains("\no ");

				StatementReader reader(_text);
				StringView keyword, values;
				while (reader.Next(keyword, values))
				{
					bool isGood = true;
					if (keyword == "v") isGood = ReadFloats(values, 3, 3, positions);
					else if (keyword == "vt") isGood = ReadFloats(values, 1, 2, uvs);
					else if (keyword == "vn") isGood = ReadFloats(values, 3, 3, normals);
					else if (keyword == "f") isGood = ReadPolygon(values);
					else if (keyword == "o" || (keyword == "g" && !hasObjects)) StartObject(TakeRest(values));
					else if (keyword == "usemtl")
					{
						materialName = TakeRest(values);
						currentPart = nullptr;
					}
					else if (keyword == "mtllib") ReadMaterials(TakeRest(values));
					else if (keyword == "s")
					{
						const StringView group = TakeWord(values);
						isFlat = group == "off" || group == "0";
					}

					if (!isGood)
					{
						Fail("line " + ToString(reader.GetLine()) + " is broken");
						return false;
					}
				}
				return true;
			}

			// Adds _count numbers to _outValues. The ones after the first _required are zero if they are missing.
			static bool ReadFloats(StringView _values, UInt32 _required, UInt32 _count, Array<Float32>& _outValues)
			{
				for (UInt32 i = 0; i < _count; i++)
				{
					const StringView word = TakeWord(_values);
					Float32& value = _outValues.Emplace(0.0f);
					if (word.IsEmpty() && i >= _required) continue;
					if (!ParseFloat(word, value)) return false;
				}
				return true;
			}

			// Indices start at 1. Negative ones count back from the last value so far.
			// An empty word means there is no index.
			static bool ReadIndex(StringView _word, UInt64 _count, Int64& _outIndex)
			{
				_outIndex = -1;
				if (_word.IsEmpty()) return true;

				Int64 index = 0;
				const char* end = _word.Data() + _word.Size();
				const auto [parsedEnd, error] = std::from_chars(_word.Data(), end, index);
				if (error != std::errc() || parsedEnd != end) return false;

				const Int64 count = static_cast<Int64>(_count);
				if (index == 0 || index > count || index < -count) return false;
				_outIndex = index > 0 ? index - 1 : count + index;
				return true;
			}

			// Each corner is position, position/uv, position//normal or position/uv/normal.
			bool ReadPolygon(StringView _values)
			{
				polygon.Clear();
				bool hasNormals = true;
				for (StringView word = TakeWord(_values); !word.IsEmpty() && !word.StartsWith("#"); word = TakeWord(_values))
				{
					StringView words[3];
					for (StringView& part : words)
					{
						part = word.Substring(0, word.Find("/"));
						word = word.Substring(Math::Min(part.Size() + 1, word.Size()));
					}

					Int64 position = -1, uv = -1, normal = -1;
					if (!word.IsEmpty() || words[0].IsEmpty() ||
						!ReadIndex(words[0], positions.Size() / 3, position) ||
						!ReadIndex(words[1], uvs.Size() / 2, uv) ||
						!ReadIndex(words[2], normals.Size() / 3, normal)) return false;

					MeshBuilder::Corner& corner = polygon.Emplace();
					corner.point = static_cast<UInt32>(position);
					corner.vertex.position = GetVector(positions, position);
					if (normal >= 0) corner.vertex.normal = GetVector(normals, normal);
					else hasNormals = false;

					// v starts at the bottom in OBJ and at the top in the engine.
					if (uv >= 0) corner.vertex.texCoord = Vector2(uvs[uv * 2], 1.0f - uvs[uv * 2 + 1]);
				}

				if (!hasNormals && isFlat) SetFlatNormals();
				GetCurrentPart().AddPolygon(polygon);
				return true;
			}

			static Vector3 GetVector(const Array<Float32>& _values, Int64 _index)
			{
				return ModelUtility::ToLeftHanded(Vector3(_values[_index * 3], _values[_index * 3 + 1], _values[_index * 3 + 2]));
			}

			// Without this the normals would be made smooth later.
			void SetFlatNormals()
			{
				Vector3 normal;
				for (UInt32 i = 1; i + 1 < polygon.Size(); i++)
				{
					const Vector3& first = polygon[0].vertex.position;
					normal += Vector3::Cross(polygon[i + 1].vertex.position - first, polygon[i].vertex.position - first);
				}
				if (normal.Length() == 0.0f) return;
				for (MeshBuilder::Corner& corner : polygon) corner.vertex.normal = normal.Normalized();
			}

			void StartObject(const String& _name)
			{
				// Files can come back to an object they had before.
				const auto [found, isNew] = objectIndices.Emplace(_name, objects.Size());
				if (isNew) objects.Emplace().name = _name;
				currentObject = found->GetValue();
				currentPart = nullptr;
			}

			MeshBuilder& GetCurrentPart()
			{
				if (currentPart != nullptr) return *currentPart;
				if (objects.IsEmpty()) StartObject("");

				Array<ObjectPart>& parts = objects[currentObject].parts;
				ObjectPart* found = DreamSTL::FindIf(parts.begin(), parts.end(), [&](const ObjectPart& _part) { return _part.materialName == materialName; });
				if (found == parts.end())
				{
					parts.Emplace().materialName = materialName;
					found = parts.end() - 1;
				}
				currentPart = &found->builder;
				return *currentPart;
			}

			void ReadMaterials(const String& _names)
			{
				// Usually this is one name that may have spaces, but it can also be several.
				String text;
				if (FileSystem::ReadWholeFile(directory / ModelUtility::ToPath(_names), text))
				{
					ReadMaterialFile(text);
					return;
				}

				StringView names = _names;
				for (StringView name = TakeWord(names); !name.IsEmpty(); name = TakeWord(names))
				{
					if (FileSystem::ReadWholeFile(directory / ModelUtility::ToPath(name), text)) ReadMaterialFile(text);
					else Warn("can't open the material file " + String(name));
				}
			}

			void ReadMaterialFile(const String& _text)
			{
				MaterialData unused;
				MaterialData* material = &unused;

				StatementReader reader(_text);
				StringView keyword, values;
				while (reader.Next(keyword, values))
				{
					if (keyword == "newmtl")
					{
						const String name = TakeRest(values);
						const bool isNew = materialIndices.Emplace(name, static_cast<Int32>(model->materials.Size())).isAdded;
						material = isNew ? &model->materials.Emplace() : &unused;
						material->name = name;
					}
					else if (keyword == "Kd")
					{
						Array<Float32> color;
						if (ReadFloats(values, 3, 3, color)) material->diffuseColor = Vector3(color[0], color[1], color[2]);
					}
					else if (keyword == "map_Kd") ReadTexture(values, material->albedoMapPath);
					else if (keyword == "map_Pr") ReadTexture(values, material->roughnessMapPath);
					else if (keyword == "map_Pm") ReadTexture(values, material->metallicMapPath);
					else if (keyword == "norm") ReadTexture(values, material->normalMapPath);
					else if (keyword == "map_Bump" || keyword == "map_bump" || keyword == "bump")
					{
						// Meant for height maps, but exporters write normal maps here.
						if (material->normalMapPath.IsEmpty()) ReadTexture(values, material->normalMapPath);
					}
				}
			}

			// Options like "-bm 1.0" can come before the file name.
			void ReadTexture(StringView _values, String& _outPath)
			{
				while (true)
				{
					SkipSpaces(_values);
					if (!_values.StartsWith("-")) break;

					const StringView option = TakeWord(_values);
					if (option == "-o" || option == "-s" || option == "-t")
					{
						// One to three numbers
						for (UInt32 i = 0; i < 3; i++)
						{
							StringView rest = _values;
							Float32 number = 0.0f;
							if (!ParseFloat(TakeWord(rest), number)) break;
							_values = rest;
						}
					}
					else
					{
						TakeWord(_values);
						if (option == "-mm") TakeWord(_values);
					}
				}

				const String name = TakeRest(_values);
				_outPath = ModelUtility::FindTexture(directory, name);
				if (_outPath.IsEmpty()) Warn("can't find the texture " + name);
			}

			Int32 FindMaterial(const String& _name)
			{
				if (_name.IsEmpty()) return -1;
				const auto [found, isMissing] = materialIndices.Emplace(_name, -1);
				if (isMissing) Warn("there is no material " + _name);
				return found->GetValue();
			}

			void BuildModel()
			{
				NodeData& root = model->rootNode;
				for (Object& object : objects)
				{
					for (UInt32 i = object.parts.Size(); i-- > 0;)
					{
						if (object.parts[i].builder.mesh.indices.IsEmpty()) object.parts.RemoveAt(i);
					}
				}
				for (UInt32 i = objects.Size(); i-- > 0;)
				{
					if (objects[i].parts.IsEmpty()) objects.RemoveAt(i);
				}

				if (objects.Size() == 1)
				{
					AddObject(objects[0], root);
					return;
				}
				root.name = filePath.GetFileNameWithoutExt();
				for (Object& object : objects) AddObject(object, root.children.Emplace());
			}

			void AddObject(Object& _object, NodeData& _outNode)
			{
				_outNode.name = _object.name.IsEmpty() ? String(filePath.GetFileNameWithoutExt()) : _object.name;
				for (UInt32 i = 0; i < _object.parts.Size(); i++)
				{
					ObjectPart& part = _object.parts[i];
					part.builder.mesh.name = i == 0 ? _outNode.name : _outNode.name + "-" + ToString(i);

					// A node holds one mesh, so each part gets a child of its own.
					NodeData* node = &_outNode;
					if (_object.parts.Size() > 1)
					{
						node = &_outNode.children.Emplace();
						node->name = _outNode.name + "_Mesh_" + ToString(i);
					}
					node->meshIndex = static_cast<Int32>(model->meshes.Size());
					node->materialIndex = FindMaterial(part.materialName);
					model->meshes.Add(Move(part.builder.mesh));
				}
			}

			Path filePath;
			Path directory;

			Array<Float32> positions;
			Array<Float32> uvs;
			Array<Float32> normals;
			Array<MeshBuilder::Corner> polygon;

			Array<Object> objects;
			HashMap<String, UInt64> objectIndices;
			UInt64 currentObject = 0;
			MeshBuilder* currentPart = nullptr; // nullptr after the object or material changed
			String materialName;
			bool isFlat = false;

			HashMap<String, Int32> materialIndices;
			SharedPtr<ModelData> model = MakeShared<ModelData>();
		};
	}

	SharedPtr<ModelData> ObjLoader::LoadFromFile(const Path& _filePath)
	{
		return ObjReader(_filePath).Read();
	}
}
