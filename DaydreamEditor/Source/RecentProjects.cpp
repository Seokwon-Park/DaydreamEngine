#include "RecentProjects.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	void RecentProjects::Add(const Path& _folder)
	{
		const Path folder = _folder;   // folders 안의 것을 넘겼을 수 있다
		Remove(folder);
		folders.Insert(0, folder);
		while (folders.Size() > MaxCount) folders.Pop();
	}

	void RecentProjects::Remove(const Path& _folder)
	{
		const UInt32 index = folders.Find(_folder);
		if (index != Array<Path>::InvalidIndex) folders.RemoveAt(index);
	}

	DataValue WriteRecentProjects(const RecentProjects& _projects)
	{
		DataValue folders = DataValue::MakeList();
		for (const Path& folder : _projects.folders) folders.Add(folder.ToString());

		DataValue data;
		data.Set("projects", Move(folders));
		data.Set("newProjectFolder", _projects.newProjectFolder.ToString());
		return data;
	}

	RecentProjects ReadRecentProjects(const DataValue& _data)
	{
		RecentProjects projects;
		const DataValue& folders = _data.Find("projects");
		for (UInt32 i = 0; i < folders.GetSize() && projects.folders.Size() < RecentProjects::MaxCount; i++)
		{
			const Path folder = folders.At(i).AsString();
			if (!folder.IsAbsolute() || projects.folders.Find(folder) != Array<Path>::InvalidIndex) continue;
			projects.folders.Add(folder);
		}
		if (const Path folder = _data.Find("newProjectFolder").AsString(); folder.IsAbsolute()) projects.newProjectFolder = folder;
		return projects;
	}

	Path GetRecentProjectsPath()
	{
		const Path folder = FileSystem::GetUserDataDirectory();
		return folder.IsEmpty() ? Path() : folder / "Daydream/Projects.json";
	}

	bool LoadRecentProjects(const Path& _file, RecentProjects& _outProjects, String& _outError)
	{
		if (!FileSystem::IsExist(_file))
		{
			_outProjects = {};
			return true;
		}
		DataValue data;
		if (!ReadDataFile(_file, data, _outError)) return false;
		_outProjects = ReadRecentProjects(data);
		return true;
	}

	bool SaveRecentProjects(const Path& _file, const RecentProjects& _projects, String& _outError)
	{
		if (!FileSystem::MakeDirectory(_file.GetParentPath()))
		{
			_outError = _file.ToString() + ": cannot create the folder";
			return false;
		}
		return WriteDataFile(_file, WriteRecentProjects(_projects), _outError);
	}
}
