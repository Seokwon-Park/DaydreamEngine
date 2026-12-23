#pragma once

#include <fstream>
#include "Path.h"

namespace Daydream
{
	class FileWriter
	{
	public:
		FileWriter(const Path& _path) : path(_path) { out.open(path, std::ios::binary); }
		~FileWriter() { Close(); }

		inline bool IsOpened() const { return out.is_open(); }
		inline void Close() { if (out.is_open()) out.close(); }

		template<typename T>
		void Write(const T& _value) { out.write((const char*)&_value, sizeof(T)); }

		void Write(const String& _str)
		{
			Write((UInt64)_str.Size());
			out.write(_str.CStr(), _str.Size());
		}

		void Write(const void* _data, UInt64 _size)
		{
			out.write((const char*)_data, _size);
		}

	private:
		Path path;
		std::ofstream out;
	};

	class FileReader
	{
	public:
		FileReader(const Path& _path) : path(_path)
		{
			in.open(path, std::ios::binary | std::ios::ate);
			if (!in.is_open()) return;
			size = static_cast<UInt64>(in.tellg());
			in.seekg(0);
		}
		~FileReader() { Close(); }

		inline bool IsOpened() const { return in.is_open(); }
		inline void Close() { if (in.is_open()) in.close(); }

		// False once anything could not be read.
		inline bool IsValid() const { return in.is_open() && !in.fail(); }
		inline UInt64 GetRemaining() { return IsValid() ? size - static_cast<UInt64>(in.tellg()) : 0; }

		template<typename T>
		void Read(T& _outValue) { in.read((char*)&_outValue, sizeof(T)); }

		void Read(String& _outStr)
		{
			const UInt64 len = ReadCount();
			_outStr.Resize(static_cast<UInt32>(len));
			in.read(_outStr.Data(), _outStr.Size());
		}

		void Read(void* _data, UInt64 _size)
		{
			in.read((char*)_data, _size);
		}

		// Reads how many items follow. A count that can't fit in the rest of the file
		// makes the reader invalid and returns 0, so broken files don't allocate huge arrays.
		UInt64 ReadCount()
		{
			UInt64 count = 0;
			Read(count);
			if (count <= GetRemaining()) return count;

			in.setstate(std::ios::failbit);
			return 0;
		}
	private:
		Path path;
		std::ifstream in;
		UInt64 size = 0;
	};
}

