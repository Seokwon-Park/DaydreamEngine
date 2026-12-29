#include "DaydreamPCH.h"
#include "ErrorBox.h"

#include "Liminal/Liminal.h"

namespace Daydream
{
	void ShowErrorBox(const String& _title, const String& _text)
	{
		Liminal::ShowErrorBox(_title.CStr(), _text.CStr());
	}
}
