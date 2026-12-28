#include "DaydreamPCH.h"
#include "DataFile.h"

#include "Json.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	bool ReadDataFile(const Path& _path, DataValue& _outValue, String& _outError)
	{
		_outValue = DataValue();

		String text;
		if (!FileSystem::ReadWholeFile(_path, text)) _outError = "cannot read the file";
		else if (ReadJson(text, _outValue, _outError)) return true;

		_outError = _path.ToString() + ": " + _outError;
		return false;
	}

	bool WriteDataFile(const Path& _path, const DataValue& _value, String& _outError)
	{
		String text;
		if (WriteJson(_value, text, _outError))
		{
			if (FileSystem::ReplaceWholeFile(_path, text)) return true;
			_outError = "cannot write the file";
		}

		_outError = _path.ToString() + ": " + _outError;
		return false;
	}
}
