#pragma once

#include "DataValue.h"

namespace Daydream
{
	// On failure returns false and _outError says what is wrong and in which line.
	bool ReadJson(StringView _text, DataValue& _outValue, String& _outError);

	// Fails for infinity and NaN, which JSON doesn't have. _outError says where in _value it is, like "entities[3].range".
	bool WriteJson(const DataValue& _value, String& _outText, String& _outError);

	// The same in one line without spaces, and without a line break at the end. For sending to another program.
	bool WriteJsonLine(const DataValue& _value, String& _outText, String& _outError);
}
