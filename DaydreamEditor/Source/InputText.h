#pragma once

#include "Daydream.h"

#include "ReverieGUI/Widgets.h"

namespace Daydream
{
	// Reverie::InputText와 같다. String을 그대로 넘길 수 있다
	Reverie::InputTextResult InputText(Reverie::Context& _gui, StringView _label, String& _text, const Reverie::InputTextDesc& _desc = {});
}
