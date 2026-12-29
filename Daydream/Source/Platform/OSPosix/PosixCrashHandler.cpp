#include "DaydreamPCH.h"
#include "Daydream/Core/CrashHandler.h"

#if !defined(_WIN32)

namespace Daydream
{
	// macOS와 Linux는 멈춰서 기다리는 창을 띄우지 않고 신호로 끝낸다
	void ExitOnCrash()
	{
	}
}

#endif
