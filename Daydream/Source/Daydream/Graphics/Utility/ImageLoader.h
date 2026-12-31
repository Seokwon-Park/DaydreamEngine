#pragma once

#include "Base/Container/Array.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	struct ImageData
	{
		Int32 width = 0;
		Int32 height = 0;
		bool isFloat = false; // 한 채널이 32비트 실수인지 8비트 정수인지
		Array<UInt8> data; // 픽셀의 바이트를 그대로 저장한다 (4채널)

		const void* GetRawDataPtr() const
		{
			return data.Data();
		}

		UInt64 GetTotalByte() const
		{
			return data.Size();
		}
	};

	class ImageLoader
	{
	public:
		// 실패하면 false. _outImage는 그대로 두고 _outError에 이유를 적는다
		static bool LoadImageFile(const Path& _path, ImageData& _outImage, String& _outError);
	};
}
