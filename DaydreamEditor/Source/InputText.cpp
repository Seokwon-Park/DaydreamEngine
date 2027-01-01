#include "InputText.h"

#include <string>

namespace Daydream
{
	Reverie::InputTextResult InputText(Reverie::Context& _gui, StringView _label, String& _text, const Reverie::InputTextDesc& _desc)
	{
		std::string text(ToStdView(_text));   // ReverieGUI는 std::string을 고친다
		const Reverie::InputTextResult result = Reverie::InputText(_gui, ToStdView(_label), text, _desc);
		if (result.changed) _text = StringView(text.data(), static_cast<UInt32>(text.size()));
		return result;
	}
}
