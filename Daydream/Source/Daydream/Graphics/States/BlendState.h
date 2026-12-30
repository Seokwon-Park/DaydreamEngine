#pragma once

namespace Daydream
{
	enum class BlendMode
	{
		Opaque,   // 덮어쓴다
		Alpha,    // 셰이더가 내보낸 알파만큼 덮는다. 불투명한 그림에 그리면 그림의 알파는 1로 남는다
	};

	struct BlendStateDesc
	{
		BlendMode mode = BlendMode::Opaque;

		bool operator==(const BlendStateDesc&) const = default;
	};

}