#include "DaydreamPCH.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

#include "Base/Data/Png.h"
#include "Base/IO/File.h"
#include "Daydream/Graphics/Utility/ImageLoader.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	// 만든 바이트를 파일로 써서 읽어 보고 지운다
	bool Load(StringView _bytes, ImageData& _outImage, String& _outError)
	{
		const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
		const std::filesystem::path native = std::filesystem::temp_directory_path() / ("DaydreamImage_" + std::to_string(time));
		const std::u8string name = native.u8string();
		const Path path(StringView(reinterpret_cast<const char*>(name.data()), static_cast<UInt32>(name.size())));
		{
			FileHandle file;
			CHECK(file.OpenForWrite(path) && file.Write(_bytes.Data(), _bytes.Size()));
		}
		const bool isLoaded = ImageLoader::LoadImageFile(path, _outImage, _outError);
		std::error_code error;
		CHECK(std::filesystem::remove(native, error));
		return isLoaded;
	}

	void CheckFailure(StringView _bytes)
	{
		ImageData image;
		image.width = 7;
		String error;
		CHECK(!Load(_bytes, image, error));
		CHECK(!error.IsEmpty());
		CHECK(image.width == 7 && image.data.IsEmpty());   // 그대로다
	}
}

TEST(ImageLoader, Png)
{
	const UInt8 pixels[] = { 10, 20, 30, 255, 40, 50, 60, 255 };
	ImageData image;
	String error;
	CHECK(Load(EncodePng(pixels, 2, 1), image, error));
	CHECK(image.width == 2 && image.height == 1 && !image.isFloat && image.data.Size() == 8);
	for (UInt32 i = 0; i < image.data.Size(); i++) CHECK(image.data[i] == pixels[i]);
}

TEST(ImageLoader, Hdr)
{
	String file = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 2\n";
	const char pixels[] = { 64, 64, 64, '\x81', 32, 32, 32, '\x81' };   // 0.5와 0.25의 두 배
	file += String(pixels, 8);
	ImageData image;
	String error;
	CHECK(Load(file, image, error));
	CHECK(image.width == 2 && image.height == 1 && image.isFloat && image.data.Size() == 2 * 4 * sizeof(Float32));
}

TEST(ImageLoader, Failures)
{
	ImageData image;
	String error;
	CHECK(!ImageLoader::LoadImageFile(Path("NoSuchFolder/NoSuchImage.png"), image, error));
	CHECK(!error.IsEmpty());

	CheckFailure("");
	CheckFailure("This is not a picture.");
	CheckFailure("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 20000\n");   // 그래픽 장치가 못 받는 크기

	// 받다가 끊긴 파일
	Array<UInt8> pixels(64 * 64 * 4);
	for (UInt32 i = 0; i < pixels.Size(); i++) pixels[i] = static_cast<UInt8>(i * i / 7);
	const String file = EncodePng(pixels.Data(), 64, 64);
	CheckFailure(StringView(file.CStr(), file.Size() / 2));
}
