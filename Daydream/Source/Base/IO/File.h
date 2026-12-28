#pragma once

#include "Base/Container/Array.h"
#include "Path.h"

namespace Daydream
{
	// 운영체제가 연 파일 하나. 버퍼가 없으므로 조금씩 읽고 쓸 때는 FileReader, FileWriter를 쓸 것.
	// 함수들은 Platform/OS*/에 플랫폼마다 따로 구현되어 있다.
	class FileHandle
	{
	public:
		FileHandle() = default;
		~FileHandle() { Close(); }

		FileHandle(const FileHandle&) = delete;
		FileHandle& operator=(const FileHandle&) = delete;

		bool OpenForRead(const Path& _path);
		bool OpenForWrite(const Path& _path);    // 이미 있으면 내용을 비운다
		void Close();
		bool IsOpened() const { return handle != InvalidHandle; }

		UInt64 GetSize() const;
		UInt64 Read(void* _data, UInt64 _size);  // 실제로 읽은 바이트 수. _size보다 작으면 파일의 끝이거나 오류
		bool Write(const void* _data, UInt64 _size);
		bool FlushToDisk();                      // 운영체제가 모아 둔 것까지 디스크에 쓸 때까지 기다린다

	private:
		static constexpr Int64 InvalidHandle = -1;
		Int64 handle = InvalidHandle;            // Windows는 HANDLE, 나머지는 파일 번호
	};

	class FileWriter
	{
	public:
		FileWriter(const Path& _path) { isValid = file.OpenForWrite(_path); }
		~FileWriter() { Close(); }

		bool IsOpened() const { return file.IsOpened(); }
		// 하나라도 쓰지 못했으면 false. 모아 둔 것이 있으므로 Close한 뒤에 확인해야 정확하다
		bool IsValid() const { return isValid; }
		void Close();

		template<typename T>
		void Write(const T& _value) { Write(&_value, sizeof(T)); }

		void Write(const String& _str)
		{
			Write(static_cast<UInt64>(_str.Size()));
			Write(_str.CStr(), _str.Size());
		}

		void Write(const void* _data, UInt64 _size);

	private:
		void Flush();

		static constexpr UInt32 BufferSize = 64 * 1024;
		FileHandle file;
		Array<UInt8> buffer;
		UInt32 bufferedSize = 0;
		bool isValid = false;
	};

	class FileReader
	{
	public:
		FileReader(const Path& _path)
		{
			isValid = file.OpenForRead(_path);
			if (isValid) remaining = file.GetSize();
		}

		bool IsOpened() const { return file.IsOpened(); }
		void Close() { file.Close(); }

		// False once anything could not be read.
		bool IsValid() const { return file.IsOpened() && isValid; }
		UInt64 GetRemaining() const { return IsValid() ? remaining : 0; }

		template<typename T>
		void Read(T& _outValue) { Read(&_outValue, sizeof(T)); }

		void Read(String& _outStr)
		{
			const UInt64 len = ReadCount();
			_outStr.Resize(static_cast<UInt32>(len));
			Read(_outStr.Data(), _outStr.Size());
		}

		void Read(void* _data, UInt64 _size);

		// Reads how many items follow. A count that can't fit in the rest of the file
		// makes the reader invalid and returns 0, so broken files don't allocate huge arrays.
		UInt64 ReadCount()
		{
			UInt64 count = 0;
			Read(count);
			if (count <= GetRemaining()) return count;

			isValid = false;
			return 0;
		}

	private:
		static constexpr UInt32 BufferSize = 64 * 1024;
		FileHandle file;
		Array<UInt8> buffer;
		UInt32 bufferPosition = 0;
		UInt32 bufferedSize = 0;
		UInt64 remaining = 0;
		bool isValid = false;
	};
}
