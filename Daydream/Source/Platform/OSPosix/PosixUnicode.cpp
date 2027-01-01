#include "DaydreamPCH.h"

#if !defined(_WIN32)

#include "Base/Unicode.h"

namespace Daydream
{
	String SystemEncodingToString(StringView)
	{
		return String();
	}
}

#endif
