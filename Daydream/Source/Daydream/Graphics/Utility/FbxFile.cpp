#include "DaydreamPCH.h"
#include "FbxFile.h"

#include "stb_image.h"

namespace Daydream
{
	namespace
	{
		const FbxNode emptyNode;
		const FbxValue emptyValue;

		constexpr StringView binaryStart = "Kaydara FBX Binary  ";
		constexpr UInt64 headerSize = 27; // The text above, 3 bytes and the version

		class FbxParser
		{
		public:
			FbxParser(const String& _bytes, String& _outError) : bytes(_bytes), error(_outError) {}

			bool ParseFile(FbxNode& _outRoot)
			{
				if (bytes.Size() < headerSize || !bytes.StartsWith(binaryStart)) return Fail("not a binary FBX file. Text FBX files are not supported");

				position = headerSize - sizeof(UInt32);
				UInt32 version = 0;
				Read(version);
				if (version < 7000 || version >= 8000) return Fail("version " + ToString(version) + " is not supported, only 7.x");
				hasLongHeaders = version >= 7500;

				bool isEnd = false;
				while (true)
				{
					FbxNode node;
					if (!ParseNode(node, bytes.Size(), 0, isEnd)) return false;
					if (isEnd) return true;
					_outRoot.children.Add(std::move(node));
				}
			}

		private:
			static constexpr UInt32 maxDepth = 64;

			bool Fail(const String& _message)
			{
				error = _message;
				return false;
			}

			bool FailBroken() { return Fail("the file is broken near byte " + ToString(position)); }

			template<typename T>
			bool Read(T& _outValue)
			{
				if (sizeof(T) > bytes.Size() - position) return FailBroken();
				memcpy(&_outValue, bytes.CStr() + position, sizeof(T));
				position += sizeof(T);
				return true;
			}

			bool ReadBytes(UInt64 _size, String& _outBytes)
			{
				if (_size > bytes.Size() - position) return FailBroken();
				_outBytes = StringView(bytes).Substring(static_cast<UInt32>(position), static_cast<UInt32>(_size));
				position += _size;
				return true;
			}

			// Offsets and counts in node headers got longer in 7.5.
			bool ReadHeaderNumber(UInt64& _outValue)
			{
				if (hasLongHeaders) return Read(_outValue);
				UInt32 value = 0;
				if (!Read(value)) return false;
				_outValue = value;
				return true;
			}

			// A header full of zeros ends a list of nodes. Then _outIsEnd is true and there is no node.
			bool ParseNode(FbxNode& _outNode, UInt64 _parentEnd, UInt32 _depth, bool& _outIsEnd)
			{
				UInt64 end = 0, valueCount = 0, valuesSize = 0;
				UInt8 nameLength = 0;
				if (!ReadHeaderNumber(end) || !ReadHeaderNumber(valueCount) || !ReadHeaderNumber(valuesSize) || !Read(nameLength)) return false;

				_outIsEnd = end == 0;
				if (_outIsEnd) return true;

				if (!ReadBytes(nameLength, _outNode.name)) return false;
				if (_depth > maxDepth || end > _parentEnd || end < position || valuesSize > end - position) return FailBroken();

				const UInt64 valuesEnd = position + valuesSize;
				for (UInt64 i = 0; i < valueCount; i++)
				{
					if (!ParseValue(_outNode.values.Emplace())) return false;
				}
				if (position != valuesEnd) return FailBroken();

				while (position < end)
				{
					FbxNode child;
					bool isLast = false;
					if (!ParseNode(child, end, _depth + 1, isLast)) return false;
					if (isLast) break;
					_outNode.children.Add(std::move(child));
				}
				return position == end || FailBroken();
			}

			template<typename T>
			bool ParseNumber(FbxValue& _outValue)
			{
				T value{};
				if (!Read(value)) return false;
				_outValue.number = static_cast<Float64>(value);
				if constexpr (std::is_integral_v<T>) _outValue.integer = static_cast<Int64>(value);
				return true;
			}

			bool ParseValue(FbxValue& _outValue)
			{
				if (!Read(_outValue.type)) return false;
				switch (_outValue.type)
				{
				case 'B':
				case 'C': return ParseNumber<UInt8>(_outValue);
				case 'Y': return ParseNumber<Int16>(_outValue);
				case 'I': return ParseNumber<Int32>(_outValue);
				case 'L': return ParseNumber<Int64>(_outValue);
				case 'F': return ParseNumber<Float32>(_outValue);
				case 'D': return ParseNumber<Float64>(_outValue);
				case 'S':
				case 'R':
				{
					UInt32 size = 0;
					return Read(size) && ReadBytes(size, _outValue.data);
				}
				case 'b':
				case 'c': return ParseArray(_outValue, 1);
				case 'i':
				case 'f': return ParseArray(_outValue, 4);
				case 'l':
				case 'd': return ParseArray(_outValue, 8);
				default: return FailBroken();
				}
			}

			bool ParseArray(FbxValue& _outValue, UInt64 _elementSize)
			{
				UInt32 count = 0, isCompressed = 0, storedSize = 0;
				if (!Read(count) || !Read(isCompressed) || !Read(storedSize)) return false;

				const UInt64 size = count * _elementSize;
				if (isCompressed == 0) return ReadBytes(size, _outValue.data);

				// zlib never makes anything more than about 1030 times smaller.
				if (storedSize > bytes.Size() - position || size > storedSize * 1100ull || size > INT32_MAX || storedSize > INT32_MAX) return FailBroken();

				_outValue.data.Resize(static_cast<UInt32>(size));
				const int written = stbi_zlib_decode_buffer(_outValue.data.Data(), static_cast<int>(size), bytes.CStr() + position, static_cast<int>(storedSize));
				if (written != static_cast<int>(size)) return FailBroken();
				position += storedSize;
				return true;
			}

			const String& bytes;
			String& error;
			UInt64 position = 0;
			bool hasLongHeaders = false;
		};
	}

	const FbxNode& FbxNode::Find(StringView _name) const
	{
		for (const FbxNode& child : children)
		{
			if (child.name == _name) return child;
		}
		return emptyNode;
	}

	const FbxValue& FbxNode::GetValue(UInt64 _index) const
	{
		return _index < values.Size() ? values[_index] : emptyValue;
	}

	bool FbxFile::Parse(const String& _bytes, FbxNode& _outRoot, String& _outError)
	{
		_outRoot = FbxNode();
		return FbxParser(_bytes, _outError).ParseFile(_outRoot);
	}
}
