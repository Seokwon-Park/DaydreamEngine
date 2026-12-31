#include "DaydreamPCH.h"

#include "Base/Container/Array.h"
#include "Base/Data/Png.h"
#include "TestFramework.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_HDR   // ImageLoaderTests가 쓴다
#define STBI_NO_STDIO
#include <stb_image.h>

using namespace Daydream;

namespace
{
	// 다른 프로그램이 읽을 수 있는지 stb_image로 확인한다. 만든 파일의 크기를 돌려준다
	template<typename F>
	UInt64 CheckPicture(UInt32 _width, UInt32 _height, F _getByte)
	{
		Array<UInt8> pixels(_width * _height * 4);
		for (UInt32 i = 0; i < pixels.Size(); i++) pixels[i] = static_cast<UInt8>(_getByte(i));

		const String file = EncodePng(pixels.Data(), _width, _height);
		int width = 0;
		int height = 0;
		int channels = 0;
		stbi_uc* read = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(file.CStr()), static_cast<int>(file.Size()), &width, &height, &channels, 4);
		CHECK(read != nullptr);
		if (read == nullptr) return 0;

		CHECK(width == static_cast<int>(_width) && height == static_cast<int>(_height) && channels == 3);
		bool isSame = true;
		for (UInt32 i = 0; i < pixels.Size(); i++) isSame = isSame && read[i] == (i % 4 == 3 ? 255 : pixels[i]);
		CHECK(isSame);
		stbi_image_free(read);
		return file.Size();
	}
}

TEST(Png, Pictures)
{
	CheckPicture(1, 1, [](UInt32 _i) { return _i * 90; });
	CheckPicture(3, 5, [](UInt32 _i) { return _i * 7; });
	CheckPicture(257, 63, [](UInt32 _i) { return _i / 4 % 257 + _i % 4 * 20; });    // 옆으로 밝아진다
	CheckPicture(100, 300, [](UInt32 _i) { return _i / 400 * (_i % 4 + 1); });         // 아래로 밝아진다

	// 거의 되풀이되지 않는 것과, 멀리 떨어져서만 되풀이되는 것
	UInt32 random = 1;
	CheckPicture(200, 150, [&random](UInt32) { random = random * 1664525u + 1013904223u; return random >> 24; });
	CheckPicture(400, 90, [](UInt32 _i) { const UInt32 place = _i % 32003; return (place * place * 31 + place) >> 7; });
}

TEST(Png, Repeats)
{
	// 길이 3부터 258을 넘는 것까지 모든 길이의 되풀이
	CheckPicture(300, 300, [](UInt32 _i) { const UInt32 x = _i / 4 % 300; const UInt32 y = _i / 1200; return x < y ? 10 : x * 37 + y * 11 + _i % 4; });

	CHECK(CheckPicture(1280, 720, [](UInt32) { return 40; }) < 30000);   // 단색은 아주 작아진다
}
