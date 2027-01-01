#include "NewProject.h"

#include "Base/Data/DataFile.h"
#include "FileList.h"

namespace Daydream
{
	bool CreateProject(const Path& _parentFolder, StringView _name, Project& _outProject, String& _outError)
	{
		if (!IsValidFileName(_name))
		{
			_outError = "\"" + String(_name) + "\" can't be used as the name of a folder.";
			return false;
		}
		if (_parentFolder.IsEmpty())
		{
			_outError = "Choose a folder for the project.";
			return false;
		}

		Project project;
		project.name = _name;
		project.folder = FileSystem::GetAbsolutePath(_parentFolder) / Path(_name);

		const String folderName = project.folder.ToString();
		if (FileSystem::IsExist(project.folder))
		{
			Array<DirectoryEntry> entries;
			if (!FileSystem::ReadDirectory(project.folder, entries))
			{
				_outError = folderName + " is not a folder that can be read.";
				return false;
			}
			if (!entries.IsEmpty())
			{
				_outError = "The folder " + folderName + " is not empty.";
				return false;
			}
		}
		else if (!FileSystem::MakeDirectory(project.folder))
		{
			_outError = "The folder " + folderName + " can't be created.";
			return false;
		}

		// 폴더보다 파일을 먼저 쓴다. 여기서 실패하면 폴더가 비어 있어서 같은 이름으로 다시 만들 수 있다
		if (!WriteDataFile(project.GetFilePath(), WriteProject(), _outError)) return false;

		const Path sceneFolder = project.GetAssetFolder() / "Scene";
		if (!FileSystem::MakeDirectory(sceneFolder))
		{
			_outError = "The folder " + sceneFolder.ToString() + " can't be created.";
			return false;
		}
		return OpenProject(project.GetFilePath(), _outProject, _outError);
	}
}
