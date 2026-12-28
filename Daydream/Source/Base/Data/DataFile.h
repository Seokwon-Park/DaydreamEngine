#pragma once

#include "DataValue.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	// The one place that decides in which format data files are written. It is JSON.
	// For another format write a pair of functions like those in Json.h and choose between them here,
	// for example by the extension or the first bytes of the file.
	//
	// On failure they return false and _outError says what is wrong, with the path.

	bool ReadDataFile(const Path& _path, DataValue& _outValue, String& _outError);
	// If it fails, the file that was there before is still there.
	bool WriteDataFile(const Path& _path, const DataValue& _value, String& _outError);
}
