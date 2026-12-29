#include "RunReport.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	RunReport::RunReport()
	{
		Logger::AddSink(this);
		isCollecting = true;
	}

	RunReport::~RunReport()
	{
		if (isCollecting) Logger::RemoveSink(this);
	}

	bool RunReport::Start(const Path& _path)
	{
		path = _path;
		DataValue data;
		data.Set("finished", false);
		return WriteFile(data);
	}

	bool RunReport::Finish(int _exitCode)
	{
		if (path.IsEmpty()) return true;

		// 여기부터는 다른 스레드가 log를 고치지 않는다
		Logger::RemoveSink(this);
		isCollecting = false;

		DataValue data;
		data.Set("finished", true);
		data.Set("exitCode", _exitCode);
		if (!reason.IsEmpty()) data.Set("reason", reason);
		data.Set("api", api);
		data.Set("frames", frameCount);
		data.Set("errors", errorCount);
		data.Set("warnings", warningCount);
		if (!commands.IsNull()) data.Set("commands", commands);
		data.Set("log", log);
		return WriteFile(data);
	}

	void RunReport::Write(const LogRecord& _record)
	{
		if (_record.level < LogLevel::Warn) return;

		_record.level == LogLevel::Warn ? warningCount++ : errorCount++;
		if (log.GetSize() >= MaxLogCount) return;

		DataValue item;
		item.Set("level", _record.level == LogLevel::Warn ? "Warn" : _record.level == LogLevel::Error ? "Error" : "Fatal");
		item.Set("category", _record.category);
		item.Set("message", _record.message);
		log.Add(Move(item));
	}

	bool RunReport::WriteFile(const DataValue& _data)
	{
		String error;
		const Path folder = path.GetParentPath();
		if (!folder.IsEmpty() && !FileSystem::MakeDirectory(folder)) error = folder.ToString() + ": cannot create the folder";
		else if (WriteDataFile(path, _data, error)) return true;

		DAYDREAM_ERROR("Could not write the report. {}", error);
		return false;
	}
}
