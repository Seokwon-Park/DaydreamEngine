#include "DaydreamPCH.h"

#include "Commands.h"
#include "EditorCommandList.h"
#include "SceneCommands.h"
#include "Workspace.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	constexpr const char* EditError = "the scene can't be edited while it is playing. Stop it first";

	struct Fixture
	{
		ComponentList components = MakeComponents();
		UpdateList updates;
		Workspace workspace{ components, updates };
		EditorCommandList commands;
		String error;

		Fixture() { AddSceneCommands(commands, workspace); }

		static ComponentList MakeComponents()
		{
			ComponentList components;
			AddEngineComponents(components);
			return components;
		}

		DataValue Write() const { return WriteScene(workspace.GetScene(), components); }

		EntityId Create(const String& _name, EntityId _parent = {})
		{
			const EntityId id = CreateEntity(workspace, _name, _parent, error);
			CHECK(!id.IsNull());
			return id;
		}

		bool Run(StringView _name, DataValue _arguments, DataValue& _outResult)
		{
			CommandCall call;
			call.arguments = Move(_arguments);
			const bool isDone = commands.Run(_name, call);
			_outResult = call.result;
			error = call.error;
			return isDone;
		}

		bool Run(StringView _name, DataValue _arguments = {})
		{
			DataValue result;
			return Run(_name, Move(_arguments), result);
		}
	};
}

// Play는 씬을 복사하고 엔티티의 번호와 ID, 부모를 그대로 둔다
TEST(Play, CopiesTheScene)
{
	Fixture test;
	const EntityId parent = test.Create("Parent");
	const EntityId child = test.Create("Child", parent);
	const DataValue before = test.Write();
	CHECK(&test.workspace.GetShownScene() == &test.workspace.GetScene());

	test.workspace.Play();
	CHECK(test.workspace.IsPlaying());
	const Scene& played = test.workspace.GetShownScene();
	CHECK(&played != &test.workspace.GetScene());
	CHECK(WriteScene(played, test.components) == before);
	CHECK(FindEntity(played, child) == FindEntity(test.workspace.GetScene(), child));
	CHECK(GetParent(played, FindEntity(played, child)) == FindEntity(played, parent));

	test.workspace.GetPlay()->Update(0.0f);
	CHECK(played.store.Find<WorldTransformComponent>(FindEntity(played, child)) != nullptr);
	CHECK(test.workspace.GetScene().store.Find<WorldTransformComponent>(FindEntity(test.workspace.GetScene(), child)) == nullptr);   // 원본은 건드리지 않는다

	test.workspace.Stop();
	CHECK(!test.workspace.IsPlaying());
	CHECK(test.workspace.GetPlay() == nullptr);
	CHECK(&test.workspace.GetShownScene() == &test.workspace.GetScene());
	CHECK(test.Write() == before);
}

// 플레이 중에는 씬을 고치는 명령이 모두 이유를 주고 실패한다
TEST(Play, EditsFailWhilePlaying)
{
	Fixture test;
	const EntityId a = test.Create("A");
	const EntityId b = test.Create("B");
	const DataValue before = test.Write();
	Workspace& workspace = test.workspace;
	workspace.Play();

	const auto checkFails = [&test](bool _isDone)
		{
			CHECK(!_isDone);
			CHECK(test.error == EditError);
			test.error.Clear();
		};
	checkFails(!CreateEntity(workspace, "C", {}, test.error).IsNull());
	checkFails(!CreateEntity(workspace, "C", a, test.error).IsNull());
	checkFails(!CreateCamera(workspace, test.error).IsNull());
	checkFails(DeleteEntity(workspace, a, test.error));
	checkFails(!DuplicateEntity(workspace, a, test.error).IsNull());
	checkFails(SetParent(workspace, a, b, test.error));
	checkFails(RenameEntity(workspace, a, "C", test.error));
	checkFails(SetField(workspace, a, "Transform", "local", {}, test.error));
	checkFails(CanAddComponent(workspace, a, "Camera", test.error));
	checkFails(AddComponent(workspace, a, "Camera", test.error));
	checkFails(RemoveComponent(workspace, a, "Transform", test.error));
	checkFails(ReplaceComponent(workspace, a, "PointLight", "SpotLight", test.error));
	CHECK(!workspace.Undo());
	CHECK(test.Write() == before);

	workspace.Stop();
	CHECK(workspace.Undo());   // 기록은 남아 있다
	CHECK(FindEntity(workspace.GetScene(), b).IsNull());
	CHECK(workspace.Redo());
	CHECK(test.Write() == before);
}

// 명령 목록에서도 플레이 중에는 씬을 고칠 수 없다
TEST(Play, CommandsWhilePlaying)
{
	Fixture test;
	const EntityId entity = test.Create("Box");
	CHECK(!test.Run("Stop"));
	CHECK(test.error == "the scene is not playing");
	CHECK(test.Run("Play"));
	CHECK(!test.Run("Play"));
	CHECK(test.error == "the scene is playing already");

	for (const EditorCommand& command : test.commands.GetCommands())
	{
		const bool changesScene = command.editsScene || command.name == "Undo" || command.name == "Redo" || command.name == "Group";
		if (changesScene) CHECK(command.GetObstacle() == EditError);   // 메뉴에서 흐리게 보인다
	}
	DataValue arguments;
	arguments.Set("entity", entity.ToString());
	CHECK(!test.Run("DeleteEntity", arguments));
	CHECK(test.error == EditError);
	CHECK(!test.Run("Undo"));
	CHECK(test.error == EditError);

	// 보고 고르는 것은 된다
	DataValue result;
	CHECK(test.Run("GetScene", {}, result));
	CHECK(result.Find("isPlaying").AsBool());
	CHECK(result.Find("entities").GetSize() == 1);
	CHECK(test.Run("GetEntity", arguments));
	CHECK(test.Run("Select", arguments));

	CHECK(test.Run("Stop"));
	CHECK(test.Run("GetScene", {}, result));
	CHECK(!result.Contains("isPlaying"));
	CHECK(test.Run("DeleteEntity", arguments));
}

// 선택은 플레이하고 정지해도 남고, 씬을 열면 플레이가 끝난다
TEST(Play, SelectionAndOpeningAScene)
{
	Fixture test;
	const EntityId entity = test.Create("Box");
	test.workspace.Select(entity);
	test.workspace.Play();
	CHECK(test.workspace.GetSelection() == entity);
	test.workspace.Stop();
	CHECK(test.workspace.GetSelection() == entity);

	test.workspace.Play();
	test.workspace.SetScene({});
	CHECK(!test.workspace.IsPlaying());
	CHECK(test.workspace.GetSelection().IsNull());
}
