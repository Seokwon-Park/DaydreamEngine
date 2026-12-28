#pragma once

#include "stb_image.h"

namespace Daydream
{
	struct ImageData
	{
		Int32 width = 0;
		Int32 height = 0;
		Array<UInt8> data; // 픽셀의 바이트를 그대로 저장한다 (8비트 정수나 32비트 실수, 4채널)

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
		template<typename T>
		static ImageData LoadAndFillImageData(const String& _bytes)
		{
			ImageData imageData;
			T* pixels = nullptr;
			const stbi_uc* bytes = reinterpret_cast<const stbi_uc*>(_bytes.CStr());
			const int size = static_cast<int>(_bytes.Size());
			if constexpr (std::is_same_v<T, stbi_uc>) { // T가 unsigned char라면
				pixels = stbi_load_from_memory(bytes, size, &imageData.width, &imageData.height, nullptr, 4); // 4채널로 강제
			}
			else
			{ // T가 float라면
				pixels = stbi_loadf_from_memory(bytes, size, &imageData.width, &imageData.height, nullptr, 4); // 4채널로 강제
			}

			DAYDREAM_CORE_ASSERT(pixels, "Failed to load image!");

			UInt64 byteCount = (UInt64)imageData.width * imageData.height * 4 * sizeof(T);
			imageData.data.Resize(byteCount);
			memcpy(imageData.data.Data(), pixels, byteCount);

			stbi_image_free(pixels);

			return imageData;
		}

		static ImageData LoadImageFile(const Path& _path);
		//HDRIImageData LoadHDRIFile(const Path& _path);
	};
}