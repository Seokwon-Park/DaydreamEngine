#include "DaydreamPCH.h"
#include "Project.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	namespace
	{
		constexpr const char* ProjectExtension = ".ddproj";
		constexpr UInt32 ProjectVersion = 1;

		bool FindProjectFile(const Path& _folder, Path& _outFile, String& _outError)
		{
			Array<DirectoryEntry> entries;
			if (!FileSystem::ReadDirectory(_folder, entries))
			{
				_outError = _folder.ToString() + ": cannot read the folder";
				return false;
			}

			Path found;
			for (const DirectoryEntry& entry : entries)
			{
				if (entry.isDirectory || !IsProjectFile(entry.path)) continue;
				if (!found.IsEmpty())
				{
					_outError = _folder.ToString() + ": there is more than one .ddproj file";
					return false;
				}
				found = entry.path;
			}
			if (found.IsEmpty())
			{
				_outError = _folder.ToString() + ": there is no .ddproj file";
				return false;
			}
			_outFile = found;
			return true;
		}
	}

	Path Project::GetFilePath() const
	{
		return folder / Path(name + ProjectExtension);
	}

	Path Project::GetAssetFolder() const
	{
		return folder / "Asset";
	}

	bool IsProjectFile(const Path& _path)
	{
		return _path.GetExtension().EqualsIgnoreCase(ProjectExtension);
	}

	DataValue WriteProject()
	{
		DataValue data;
		data.Set("version", ProjectVersion);
		return data;
	}

	bool ReadProject(const DataValue& _data, String& _outError)
	{
		const auto fail = [&_outError](StringView _message)
			{
				_outError = _message;
				return false;
			};

		if (_data.GetType() != DataValue::Type::Object) return fail("a project must be an object");
		if (_data.Find("version").AsUInt() != ProjectVersion) return fail("version must be " + ToString(ProjectVersion));
		for (UInt32 i = 0; i < _data.GetSize(); i++)
		{
			const String& key = _data.GetKey(i);
			if (key != "version") return fail(key + " is unknown");
		}
		return true;
	}

	bool OpenProject(const Path& _path, Project& _outProject, String& _outError)
	{
		// 디스크에 있는 이름을 써야 같은 프로젝트가 언제나 같은 경로가 된다
		Path file;
		if (!FileSystem::GetRealPath(_path, file))
		{
			_outError = _path.ToString() + ": there is no such file or folder";
			return false;
		}
		if (FileSystem::IsDirectory(file))
		{
			if (!FindProjectFile(Path(file), file, _outError)) return false;
		}
		else if (!IsProjectFile(file))
		{
			_outError = file.ToString() + ": this is not a .ddproj file";
			return false;
		}

		DataValue data;
		if (!ReadDataFile(file, data, _outError)) return false;
		if (!ReadProject(data, _outError))
		{
			_outError = file.ToString() + ": " + _outError;
			return false;
		}

		_outProject.name = file.GetFileNameWithoutExt();
		_outProject.folder = file.GetParentPath();
		return true;
	}
}
