#include "DaydreamPCH.h"
#include "Png.h"

#include "Base/Container/Array.h"

// PNG: https://www.w3.org/TR/png-3/  압축(deflate): https://www.rfc-editor.org/rfc/rfc1951
namespace Daydream
{
	namespace
	{
		constexpr UInt32 PixelSize = 3;   // RGB

		void AddBigEndian(Array<UInt8>& _bytes, UInt32 _value)
		{
			for (Int32 shift = 24; shift >= 0; shift -= 8) _bytes.Add(static_cast<UInt8>(_value >> shift));
		}

		UInt32 GetCrc(const UInt8* _data, UInt64 _size)
		{
			UInt32 crc = 0xFFFFFFFFu;
			for (UInt64 i = 0; i < _size; i++)
			{
				crc ^= _data[i];
				for (UInt32 bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xEDB88320u : 0u);
			}
			return ~crc;
		}

		UInt32 GetAdler(const Array<UInt8>& _data)
		{
			UInt32 a = 1;
			UInt32 b = 0;
			for (const UInt8 byte : _data)
			{
				a = (a + byte) % 65521;
				b = (b + a) % 65521;
			}
			return b << 16 | a;
		}

		void AddChunk(Array<UInt8>& _file, const char* _type, const Array<UInt8>& _data)
		{
			AddBigEndian(_file, static_cast<UInt32>(_data.Size()));
			const UInt64 start = _file.Size();
			for (UInt32 i = 0; i < 4; i++) _file.Add(static_cast<UInt8>(_type[i]));
			for (const UInt8 byte : _data) _file.Add(byte);
			AddBigEndian(_file, GetCrc(_file.Data() + start, _file.Size() - start));
		}

		// 압축된 자료의 비트. 바이트마다 낮은 비트부터 채운다
		class BitWriter
		{
		public:
			explicit BitWriter(Array<UInt8>& _bytes) : bytes(_bytes) {}

			void Write(UInt32 _value, UInt32 _count)
			{
				pending |= _value << pendingCount;
				pendingCount += _count;
				while (pendingCount >= 8)
				{
					bytes.Add(static_cast<UInt8>(pending));
					pending >>= 8;
					pendingCount -= 8;
				}
			}

			// 허프만 부호만은 높은 비트부터 쓴다
			void WriteCode(UInt32 _code, UInt32 _count)
			{
				UInt32 reversed = 0;
				for (UInt32 i = 0; i < _count; i++) reversed |= (_code >> i & 1) << (_count - 1 - i);
				Write(reversed, _count);
			}

			void Finish() { if (pendingCount > 0) Write(0, 8 - pendingCount); }
		private:
			Array<UInt8>& bytes;
			UInt32 pending = 0;
			UInt32 pendingCount = 0;
		};

		// 표준이 정해 둔 부호. 0~255는 바이트, 256은 끝, 257부터는 반복의 길이
		void WriteSymbol(BitWriter& _writer, UInt32 _symbol)
		{
			if (_symbol < 144) _writer.WriteCode(0x30 + _symbol, 8);
			else if (_symbol < 256) _writer.WriteCode(0x190 + _symbol - 144, 9);
			else if (_symbol < 280) _writer.WriteCode(_symbol - 256, 7);
			else _writer.WriteCode(0xC0 + _symbol - 280, 8);
		}

		// "_distance 바이트 앞에서부터 _length 바이트를 되풀이"
		void WriteRepeat(BitWriter& _writer, UInt32 _length, UInt32 _distance)
		{
			// 길이와 거리는 구간의 번호를 쓰고, 구간 안의 위치를 그대로 쓴다. 길이는 구간 4개, 거리는 2개마다 폭이 두 배가 된다
			if (_length == 258) WriteSymbol(_writer, 285);
			else
			{
				UInt32 extra = 0;
				UInt32 offset = _length - 3;
				while (offset >= 8u << extra) extra++;
				WriteSymbol(_writer, 257 + extra * 4 + (offset >> extra));
				_writer.Write(offset & ((1u << extra) - 1), extra);
			}

			UInt32 extra = 0;
			const UInt32 offset = _distance - 1;
			while (offset >= 4u << extra) extra++;
			_writer.WriteCode(extra * 2 + (offset >> extra), 5);
			_writer.Write(offset & ((1u << extra) - 1), extra);
		}

		Array<UInt8> Compress(const Array<UInt8>& _data)
		{
			constexpr UInt32 HashBits = 15;
			constexpr UInt32 MaxDistance = 32768;
			constexpr UInt32 MinLength = 3;
			constexpr UInt32 MaxLength = 258;

			Array<UInt8> bytes;
			bytes.Add(0x78);   // deflate, 32KB 안에서 되풀이를 찾는다
			bytes.Add(0x01);
			BitWriter writer(bytes);
			writer.Write(1, 1);   // 마지막 블록
			writer.Write(1, 2);   // 표준이 정해 둔 허프만 부호

			const UInt32 size = static_cast<UInt32>(_data.Size());
			Array<UInt32> lastPlaces(1u << HashBits);   // 세 바이트가 마지막으로 나온 곳 + 1
			for (UInt32& place : lastPlaces) place = 0;

			UInt32 i = 0;
			while (i < size)
			{
				UInt32 length = 0;
				UInt32 distance = 0;
				if (i + MinLength <= size)
				{
					UInt32& place = lastPlaces[((_data[i] | _data[i + 1] << 8 | _data[i + 2] << 16) * 0x9E3779B1u) >> (32 - HashBits)];
					if (place != 0 && i - (place - 1) <= MaxDistance)
					{
						distance = i - (place - 1);
						while (length < MaxLength && i + length < size && _data[i + length] == _data[i + length - distance]) length++;
					}
					place = i + 1;
				}

				if (length >= MinLength)
				{
					WriteRepeat(writer, length, distance);
					i += length;
				}
				else
				{
					WriteSymbol(writer, _data[i]);
					i++;
				}
			}
			WriteSymbol(writer, 256);
			writer.Finish();
			AddBigEndian(bytes, GetAdler(_data));
			return bytes;
		}

		// 압축이 잘 되도록 바이트 대신 옆이나 위의 픽셀과의 차이를 쓴다. 줄마다 차이가 가장 작은 방법을 고른다
		void AddFilteredRow(Array<UInt8>& _data, const Array<UInt8>& _row, const Array<UInt8>& _above)
		{
			const UInt32 size = static_cast<UInt32>(_row.Size());
			const auto filter = [&](UInt32 _method, UInt32 _index) -> UInt8
				{
					const Int32 left = _index >= PixelSize ? _row[_index - PixelSize] : 0;
					const Int32 guess = _method == 0 ? 0 : _method == 1 ? left : _above[_index];
					return static_cast<UInt8>(_row[_index] - guess);
				};

			UInt32 bestMethod = 0;
			UInt64 bestSum = UINT64_MAX;
			for (UInt32 method = 0; method < 3; method++)   // 그대로, 왼쪽, 위
			{
				UInt64 sum = 0;
				for (UInt32 i = 0; i < size; i++)
				{
					const UInt8 value = filter(method, i);
					sum += value < 128 ? value : 256 - value;
				}
				if (sum < bestSum)
				{
					bestSum = sum;
					bestMethod = method;
				}
			}

			_data.Add(static_cast<UInt8>(bestMethod));
			for (UInt32 i = 0; i < size; i++) _data.Add(filter(bestMethod, i));
		}
	}

	String EncodePng(const UInt8* _pixels, UInt32 _width, UInt32 _height)
	{
		Array<UInt8> header;
		AddBigEndian(header, _width);
		AddBigEndian(header, _height);
		constexpr UInt8 Format[] = { 8, 2, 0, 0, 0 };   // 8비트, RGB, 나머지는 기본값
		for (const UInt8 value : Format) header.Add(value);

		Array<UInt8> data;
		data.Reserve((_width * PixelSize + 1) * _height);
		Array<UInt8> row(_width * PixelSize);
		Array<UInt8> above(_width * PixelSize);
		for (UInt8& value : above) value = 0;
		for (UInt32 y = 0; y < _height; y++)
		{
			for (UInt32 x = 0; x < _width; x++)
			{
				const UInt8* pixel = _pixels + (static_cast<UInt64>(y) * _width + x) * 4;
				for (UInt32 i = 0; i < PixelSize; i++) row[x * PixelSize + i] = pixel[i];
			}
			AddFilteredRow(data, row, above);
			row.Swap(above);
		}

		Array<UInt8> file;
		constexpr UInt8 Signature[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
		for (const UInt8 value : Signature) file.Add(value);
		AddChunk(file, "IHDR", header);
		AddChunk(file, "IDAT", Compress(data));
		AddChunk(file, "IEND", {});
		return String(StringView(reinterpret_cast<const char*>(file.Data()), file.Size()));
	}
}
