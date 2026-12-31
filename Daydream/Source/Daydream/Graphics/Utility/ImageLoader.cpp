#include "DaydreamPCH.h"
#include "ImageLoader.h"

#include "Base/IO/FileSystem.h"
#include "stb_image.h"

#include <cstring>

namespace Daydream
{
	namespace
	{
		constexpr int MaxImageSize = 16384;            // 그래픽 장치가 받는 텍스처 한 변의 크기
		constexpr UInt64 MaxImageBytes = 0x7FFFFFFF;   // 업로드하는 쪽이 크기를 32비트로 센다
	}

	bool ImageLoader::LoadImageFile(const Path& _path, ImageData& _outImage, String& _outError)
	{
		// stb_image는 한글 경로를 열지 못해서 직접 읽어서 넘긴다
		String file;
		if (!FileSystem::ReadWholeFile(_path, file) || file.Size() > MaxImageBytes)
		{
			_outError = "The file can't be read.";
			return false;
		}
		const stbi_uc* bytes = reinterpret_cast<const stbi_uc*>(file.CStr());
		const int size = static_cast<int>(file.Size());

		// 픽셀을 풀기 전에 크기부터 본다
		int width = 0;
		int height = 0;
		int channels = 0;
		if (!stbi_info_from_memory(bytes, size, &width, &height, &channels))
		{
			_outError = "It is not an image that can be read.";
			return false;
		}
		const bool isFloat = stbi_is_hdr_from_memory(bytes, size) != 0;
		const UInt64 byteCount = static_cast<UInt64>(width) * height * 4 * (isFloat ? sizeof(Float32) : sizeof(stbi_uc));
		if (width > MaxImageSize || height > MaxImageSize || byteCount > MaxImageBytes)
		{
			_outError = "The image is too large. (" + ToString(width) + " x " + ToString(height) + ")";
			return false;
		}

		// 4채널로 강제
		void* pixels = isFloat ? static_cast<void*>(stbi_loadf_from_memory(bytes, size, &width, &height, nullptr, 4))
			: static_cast<void*>(stbi_load_from_memory(bytes, size, &width, &height, nullptr, 4));
		if (pixels == nullptr)
		{
			_outError = String("The image is broken. (") + stbi_failure_reason() + ")";
			return false;
		}

		_outImage.width = width;
		_outImage.height = height;
		_outImage.isFloat = isFloat;
		_outImage.data.Resize(static_cast<UInt32>(byteCount));
		memcpy(_outImage.data.Data(), pixels, byteCount);
		stbi_image_free(pixels);
		return true;
	}
}
