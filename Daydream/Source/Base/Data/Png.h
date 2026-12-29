#pragma once

#include "Base/Wrappers.h"

namespace Daydream
{
	// PNG 파일의 내용을 만든다. _pixels는 맨 위 줄부터 빈틈없이 이어지는 RGBA 8비트다. 화면을 찍는 데 쓰므로 투명도는 버린다
	String EncodePng(const UInt8* _pixels, UInt32 _width, UInt32 _height);
}
