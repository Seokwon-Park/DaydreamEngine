#include "DaydreamPCH.h"
#include "ImageLoader.h"
#include "stb_image.h"

namespace Daydream
{
	ImageData ImageLoader::LoadImageFile(const Path& _path)
	{
		// stb_image는 한글 경로를 열지 못해서 직접 읽어서 넘긴다
		String bytes;
		if (!FileSystem::ReadWholeFile(_path, bytes)) DAYDREAM_CORE_ERROR("Failed to open image {}", _path.ToString());

		if (stbi_is_hdr_from_memory(reinterpret_cast<const stbi_uc*>(bytes.CStr()), static_cast<int>(bytes.Size())))
		{
			return LoadAndFillImageData<Float32>(bytes);
		}
		else
		{
			return LoadAndFillImageData<stbi_uc>(bytes);
		}
		return ImageData();
	}

	//HDRIImageData LoadHDRIFile(const Path& _path)
	//{
	//	HDRIImageData imageData;

	//	int channel;
	//	Float32* pixels = stbi_loadf(_path.string().c_str(), &imageData.width, &imageData.height, &channel, 0);
	//	DAYDREAM_CORE_ASSERT(pixels, "Failed to load image!");

	//	UInt32 imageSize = imageData.width * imageData.height;
	//	imageData.data.resize(imageSize * 4);
	//	if (channel == 3)
	//	{
	//		for (int i = 0; i < imageSize; i++)
	//		{
	//			imageData.data[i * 4] = pixels[i * 3];
	//			imageData.data[i * 4 + 1] = pixels[i * 3 + 1];
	//			imageData.data[i * 4 + 2] = pixels[i * 3 + 2];
	//			imageData.data[i * 4 + 3] = 1.0f;
	//		}
	//	}
	//	else if (channel == 4)
	//	{
	//		memcpy(imageData.data.data(), pixels, imageSize * 4);
	//	}
	//	stbi_image_free(pixels);

	//	return imageData;
	//}
}