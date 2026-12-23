#include "DaydreamPCH.h"
#include "File.h"

#include <cstring>

namespace Daydream
{
	void FileWriter::Close()
	{
		if (!file.IsOpened()) return;
		Flush();
		file.Close();
	}

	void FileWriter::Flush()
	{
		if (bufferedSize > 0 && !file.Write(buffer.Data(), bufferedSize)) isValid = false;
		bufferedSize = 0;
	}

	void FileWriter::Write(const void* _data, UInt64 _size)
	{
		if (!file.IsOpened() || _size == 0) return;

		if (bufferedSize + _size > BufferSize) Flush();
		if (_size >= BufferSize)
		{
			if (!file.Write(_data, _size)) isValid = false;
			return;
		}

		if (buffer.IsEmpty()) buffer.Resize(BufferSize);
		std::memcpy(buffer.Data() + bufferedSize, _data, static_cast<size_t>(_size));
		bufferedSize += static_cast<UInt32>(_size);
	}

	void FileReader::Read(void* _data, UInt64 _size)
	{
		if (!IsValid() || _size == 0) return;
		if (_size > remaining)
		{
			isValid = false;
			return;
		}
		remaining -= _size;

		UInt8* out = static_cast<UInt8*>(_data);
		const UInt64 buffered = bufferedSize - bufferPosition;
		const UInt64 fromBuffer = _size < buffered ? _size : buffered;
		if (fromBuffer > 0)
		{
			std::memcpy(out, buffer.Data() + bufferPosition, static_cast<size_t>(fromBuffer));
			bufferPosition += static_cast<UInt32>(fromBuffer);
			out += fromBuffer;
			_size -= fromBuffer;
		}
		if (_size == 0) return;

		// 큰 것은 버퍼를 거치지 않고 바로 읽는다
		if (_size >= BufferSize)
		{
			if (file.Read(out, _size) != _size) isValid = false;
			return;
		}

		if (buffer.IsEmpty()) buffer.Resize(BufferSize);
		bufferPosition = 0;
		bufferedSize = static_cast<UInt32>(file.Read(buffer.Data(), BufferSize));
		if (bufferedSize < _size)
		{
			isValid = false; // 읽는 도중에 파일이 줄었다
			return;
		}
		std::memcpy(out, buffer.Data(), static_cast<size_t>(_size));
		bufferPosition = static_cast<UInt32>(_size);
	}
}
