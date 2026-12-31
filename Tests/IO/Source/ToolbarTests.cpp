#include "DaydreamPCH.h"

#include "Toolbar.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct Fixture
	{
		Toolbar toolbar;
		EditorCommandList commands;

		Fixture()
		{
			toolbar.AddGroup("File", {});
			toolbar.AddGroup("Edit", {});
			toolbar.AddGroup("Play", {});
			toolbar.AddCommands(commands);
		}

		void Run(StringView _name)
		{
			CommandCall call;
			CHECK(commands.Run(_name, call));
		}
	};
}

// 묶음마다 켜고 끄는 명령이 생긴다
TEST(Toolbar, Commands)
{
	Fixture test;
	CHECK(test.commands.GetCommands().Size() == 3);
	const EditorCommand* command = test.commands.Find("ShowPlayToolbar");
	REQUIRE(command != nullptr);
	CHECK(command->label == "Play");
	CHECK(command->isChecked());
	CHECK(test.toolbar.GetHiddenGroups().IsEmpty());

	test.Run("ShowPlayToolbar");
	CHECK(!command->isChecked());
	CHECK(test.commands.Find("ShowEditToolbar")->isChecked());   // 다른 묶음은 그대로다
	REQUIRE(test.toolbar.GetHiddenGroups().Size() == 1);
	CHECK(test.toolbar.GetHiddenGroups()[0] == "Play");

	test.Run("ShowPlayToolbar");
	CHECK(command->isChecked());
	CHECK(test.toolbar.GetHiddenGroups().IsEmpty());
}

// 저장한 뒤에 생긴 묶음은 보이고, 없어진 묶음의 이름은 버린다
TEST(Toolbar, HiddenGroups)
{
	Fixture test;
	test.toolbar.SetHiddenGroups({ "Edit", "Removed" });
	REQUIRE(test.toolbar.GetHiddenGroups().Size() == 1);
	CHECK(test.toolbar.GetHiddenGroups()[0] == "Edit");
	CHECK(test.commands.Find("ShowPlayToolbar")->isChecked());

	test.toolbar.SetHiddenGroups({});
	CHECK(test.toolbar.GetHiddenGroups().IsEmpty());
}
