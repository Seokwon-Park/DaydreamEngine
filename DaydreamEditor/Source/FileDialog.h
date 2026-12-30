#pragma once

#include <string>

#include <Daydream.h>
#include "DialogQueue.h"
#include "FileList.h"
#include "ReverieGUI/Table.h"

namespace Daydream
{
	enum class FileDialogKind
	{
		Open,     // 있는 파일을 고른다
		Save,     // 새 이름을 써도 된다. 있는 파일을 고르면 덮어쓸지 묻는다
		Folder,   // 폴더를 고른다. 파일은 보이지 않는다
	};

	struct FileDialogDesc
	{
		FileDialogKind kind = FileDialogKind::Open;
		String title;
		Path folder;                         // 처음에 보일 폴더. 비었거나 없는 폴더면 마지막으로 고른 곳
		String fileName;                     // 이름 칸에 미리 써 둔다
		Array<FileFilter> filters;           // 비어 있으면 모든 파일. 저장할 때 확장자를 쓰지 않으면 고른 것의 첫 확장자를 붙인다
		Function<void(const Path&)> action;  // 고르면 할 일. 창이 닫힌 뒤에 부른다. 작업 폴더 안의 파일은 "Asset/a.png"처럼 상대 경로로 넘긴다
	};

	// 파일이나 폴더를 고르는 창. 떠 있는 동안 에디터의 나머지는 반응하지 않고, 부른 쪽은 답을 기다리지 않는다.
	//
	//	fileDialog.Show({ .kind = FileDialogKind::Open, .title = "Open Scene", .filters = { SceneFilter },
	//		.action = [this](const Path& _path) { OpenScene(_path); } });
	class FileDialog
	{
	public:
		// _dialogs는 이 창보다 오래 살아야 한다. 덮어쓸지 묻는 창을 띄운다
		explicit FileDialog(DialogQueue& _dialogs) : dialogs(_dialogs) {}

		void Show(FileDialogDesc _desc);
		String GetTitle() const { return isOpen ? desc.title : String(); }   // 떠 있지 않으면 비어 있다
		void Draw(Reverie::Context& _gui);   // DialogQueue::Draw보다 먼저 매 프레임 부른다

		const Path& GetLastFolder() const { return lastFolder; }   // 마지막으로 파일을 고른 폴더
		void SetLastFolder(const Path& _folder) { lastFolder = _folder; }

		FileOrder GetOrder() const { return static_cast<FileOrder>(sort.column); }
		bool IsOrderDescending() const { return sort.descending; }
		void SetOrder(FileOrder _order, bool _isDescending) { sort = { static_cast<int>(_order), _isDescending }; }   // 다음에 띄울 때부터 적용된다
	private:
		bool OpenFolder(const Path& _folder);   // 읽지 못하면 보던 폴더에 남는다
		void ReadItems();
		void RefreshIfChanged(Float32 _deltaTime);

		void Submit();                          // 고른 폴더로 들어가거나, 이름 칸의 파일로 끝낸다
		void SubmitFile(const Path& _path);
		void Finish(const Path& _path);

		void DrawPathRow(Reverie::Context& _gui);
		void DrawPlaces(Reverie::Context& _gui);
		void DrawList(Reverie::Context& _gui);
		bool DrawItem(Reverie::Context& _gui, const Reverie::TableScope& _table, const FileListItem& _item);   // 두 번 눌렀거나 Enter를 눌렀으면 true
		void DrawNewFolder(Reverie::Context& _gui);

		const FileFilter& GetFilter() const;

		struct Place
		{
			String name;
			Path path;
		};

		DialogQueue& dialogs;
		Path lastFolder = "Asset";

		bool isOpen = false;
		bool isFirstFrame = false;
		FileDialogDesc desc;
		Array<Place> places;
		Array<String> filterNames;
		int filterIndex = 0;

		Path folder;   // 보고 있는 폴더. 늘 절대 경로다
		UInt64 folderWriteTime = 0;
		Float32 timeUntilCheck = 0.0f;
		Array<FileListItem> items;
		Reverie::TableSort sort;   // column은 FileOrder의 번호다

		Path selected;              // 목록에서 고른 줄
		std::string pathText;       // 경로 칸. 입력하지 않는 동안에는 folder와 같다
		std::string nameText;
		bool isPathSubmitted = false;   // 이번 프레임에 경로 칸에서 Enter를 쳤다
		std::string newFolderName;
		bool newFolderIsNew = false;    // 이번 프레임에 새 폴더 창을 열었다
		String error;               // 버튼 옆에 보인다
		String newFolderError;
	};
}
