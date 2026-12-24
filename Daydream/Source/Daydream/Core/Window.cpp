#include "DaydreamPCH.h"
#include "Window.h"

#include "Platform/Liminal/LiminalWindow.h"

namespace Daydream
{
	UniquePtr<DaydreamWindow> DaydreamWindow::Create(const WindowDesc& _desc)
	{
		UniquePtr<LiminalWindow> window = MakeUnique<LiminalWindow>(_desc);
		if (window->GetNativeWindow() == nullptr)
		{
			return nullptr;
		}
		return window;
	}
}
