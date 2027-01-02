#include "DaydreamPCH.h"
#include "SceneCommands.h"

#include <limits>

#include "Commands.h"
#include "CommandStep.h"
#include "SceneEdit.h"

namespace Daydream
{
	namespace
	{
		const char* GetTypeName(FieldType _type)
		{
			switch (_type)
			{
			case FieldType::Float:     return "Float";
			case FieldType::Vector3:   return "Vector3";
			case FieldType::Color:     return "Color";
			case FieldType::Transform: return "Transform";
			case FieldType::String:    return "String";
			case FieldType::Texture:   return "Texture";
			case FieldType::Mesh:      return "Mesh";
			case FieldType::Material:  return "Material";
			default:                   return "";
			}
		}

		DataValue WriteIds(const Array<EntityId>& _entities)
		{
			DataValue list = DataValue::MakeList();
			for (EntityId id : _entities) list.Add(id.ToString());
			return list;
		}

		// 컴포넌트는 이름만 준다. 값까지 주면 엔티티가 많을 때 너무 길다
		DataValue DescribeScene(const Workspace& _workspace)
		{
			const DataValue scene = WriteScene(_workspace.GetShownScene(), _workspace.GetComponents());
			DataValue result;
			result.Set("name", scene.Find("name"));
			if (_workspace.IsPlaying()) result.Set("isPlaying", true);
			const Array<EntityId>& selection = _workspace.GetSelectedEntities();
			if (selection.Size() == 1) result.Set("selection", selection[0].ToString());
			if (selection.Size() > 1) result.Set("selection", WriteIds(selection));

			DataValue entities = DataValue::MakeList();
			for (UInt32 i = 0; i < scene.Find("entities").GetSize(); i++)
			{
				DataValue entity = scene.Find("entities").At(i);
				DataValue components = DataValue::MakeList();
				for (UInt32 j = 0; j < entity.Find("components").GetSize(); j++) components.Add(entity.Find("components").GetKey(j));
				entity.Set("components", Move(components));
				entities.Add(Move(entity));
			}
			result.Set("entities", Move(entities));
			return result;
		}

		DataValue DescribeEntity(const Workspace& _workspace, Entity _entity)
		{
			const Scene& scene = _workspace.GetShownScene();
			DataValue result = WriteEntity(scene, _entity, _workspace.GetComponents());
			if (const Entity parent = GetParent(scene, _entity); !parent.IsNull()) result.Set("parent", GetId(scene, parent).ToString());

			DataValue children = DataValue::MakeList();
			for (Entity child : scene.store.Find<HierarchyComponent>(_entity)->children) children.Add(GetId(scene, child).ToString());
			result.Set("children", Move(children));
			return result;
		}

		DataValue DescribeComponents(const ComponentList& _components)
		{
			// 필드를 읽으려면 컴포넌트를 가진 엔티티가 있어야 한다
			DreamECS::EntityStore store;
			const Entity entity = store.Create();

			DataValue result = DataValue::MakeList();
			for (const ComponentType& type : _components.GetTypes())
			{
				type.add(store, entity);
				DataValue fields = DataValue::MakeList();
				for (const Field& field : type.getFields(store, entity))
				{
					DataValue item;
					item.Set("name", field.name);
					item.Set("type", GetTypeName(field.type));
					item.Set("default", WriteField(field));
					if (field.min != std::numeric_limits<Float32>::lowest()) item.Set("min", field.min);
					if (field.max != std::numeric_limits<Float32>::max()) item.Set("max", field.max);
					fields.Add(Move(item));
				}
				DataValue component;
				component.Set("name", type.name);
				if (!type.group.IsEmpty()) component.Set("group", type.group);
				if (type.isRequired) component.Set("isRequired", true);
				component.Set("fields", Move(fields));
				result.Add(Move(component));
			}
			return result;
		}

		// 만든 엔티티의 ID를 결과로 준다
		bool ReturnEntity(CommandCall& _call, EntityId _entity)
		{
			if (_entity.IsNull()) return false;
			_call.result.Set("entity", _entity.ToString());
			return true;
		}

		void AddReadCommands(EditorCommandList& _commands, Workspace& _workspace)
		{
			_commands.Add("GetScene", [&_workspace](CommandCall& _call)
				{
					_call.result = DescribeScene(_workspace);
					return true;
				})
				.ReadOnly()
				.Description("List the entities of the scene with their IDs, names, parents and the names of their components. \"selection\" is the selected entity, or a list if there are several. While it is playing, this is the copy that is playing.");

			_commands.Add("GetEntity", [&_workspace](CommandCall& _call)
				{
					const EntityId id = _call.GetEntity("entity");
					const Entity entity = FindEntity(_workspace.GetShownScene(), id);
					if (entity.IsNull())
					{
						_call.error = "there is no entity " + id.ToString();
						return false;
					}
					_call.result = DescribeEntity(_workspace, entity);
					return true;
				})
				.Parameter("entity", ParameterType::Entity)
				.ReadOnly()
				.Description("Get the components of an entity with all their values, its parent and its children.");

			_commands.Add("ListComponents", [&_workspace](CommandCall& _call)
				{
					_call.result = DescribeComponents(_workspace.GetComponents());
					return true;
				})
				.ReadOnly()
				.Description("List the components an entity can have and their fields. An entity can have only one component of a group. Those with isRequired are on every entity and can't be removed.");
		}

		// 하나라도 실패하면 모두 취소한다. 그때는 안에서 붙인 이름도 없어진다
		bool RunGroup(const EditorCommandList& _commands, Workspace& _workspace, CommandCall& _call)
		{
			EntityNames names = _call.names != nullptr ? *_call.names : EntityNames();
			DataValue entities = DataValue::MakeObject();
			SceneEdit edit(_workspace, _call.GetString("name"));

			const DataValue& list = _call.GetValue("commands");
			for (UInt32 i = 0; i < list.GetSize(); i++)
			{
				CommandStep step;
				CommandCall call;
				bool isOk = step.Read(list.At(i), call.error);
				if (const EditorCommand* command = _commands.Find(step.command); isOk && command != nullptr && !command->editsScene)
				{
					call.error = "only commands that edit the scene can be in a group";
					isOk = false;
				}
				isOk = isOk && step.Run(_commands, names, call) && step.NameResult(names, call);
				DAYDREAM_ASSERT(!call.finish && call.framesToWait == 0, "A command that edits the scene must not wait!");
				if (!isOk)
				{
					_call.error = "command " + ToString(i + 1) + (step.command.IsEmpty() ? String() : " (" + step.command + ")") + ": " + call.error;
					return false;
				}
				if (!step.resultName.IsEmpty()) entities.Set(step.resultName, *names.Find(step.resultName));
			}
			edit.Finish();
			if (_call.names != nullptr) *_call.names = Move(names);
			if (entities.GetSize() > 0) _call.result.Set("entities", Move(entities));
			return true;
		}

		void AddPlayCommands(EditorCommandList& _commands, Workspace& _workspace)
		{
			_commands.Add("Play", [&_workspace] { _workspace.Play(); })
				.Shortcut("F5")
				.BlockedBy([&_workspace] { return _workspace.IsPlaying() ? "the scene is playing already" : ""; })
				.Description("Play a copy of the scene. Commands that edit the scene fail until Stop. SaveScene saves the scene as it was before Play.");

			_commands.Add("Stop", [&_workspace] { _workspace.Stop(); })
				.Shortcut("Shift+F5")
				.BlockedBy([&_workspace] { return _workspace.IsPlaying() ? "" : "the scene is not playing"; })
				.Description("Stop playing and throw the copy away. The scene is as it was before Play.");
		}

		void AddEditCommands(EditorCommandList& _commands, Workspace& _workspace)
		{
			const auto whilePlaying = [&_workspace]
				{
					String reason;
					(void)_workspace.CanEdit(reason);
					return reason;
				};

			_commands.Add("Undo", [&_workspace](CommandCall& _call)
				{
					_workspace.EndMerging();   // 처음 값으로 돌아온 편집은 여기서 없어진다. 그 앞의 것을 되돌린다
					const String name = _workspace.GetUndoName();
					if (_workspace.Undo()) _call.result.Set("undone", name);
					return true;
				})
				.Shortcut("Ctrl+Z")
				.Repeats()
				.EnabledIf([&_workspace] { return _workspace.CanUndo(); })
				.BlockedBy(whilePlaying)
				.Detail([&_workspace] { return String(_workspace.GetUndoName()); })
				.Description("Undo the last edit of the scene, even if a person made it. Returns its name.");

			_commands.Add("Redo", [&_workspace](CommandCall& _call)
				{
					_workspace.EndMerging();
					const String name = _workspace.GetRedoName();
					if (_workspace.Redo()) _call.result.Set("redone", name);
					return true;
				})
				.Shortcut("Ctrl+Y")
				.Shortcut("Ctrl+Shift+Z")
				.Repeats()
				.EnabledIf([&_workspace] { return _workspace.CanRedo(); })
				.BlockedBy(whilePlaying)
				.Detail([&_workspace] { return String(_workspace.GetRedoName()); })
				.Description("Do the last undone edit again. Returns its name.");

			_commands.Add("Group", [&_commands, &_workspace](CommandCall& _call) { return RunGroup(_commands, _workspace, _call); })
				.Parameter("name", ParameterType::String, "What Undo shows, like \"Build a room\".")
				.Parameter("commands", ParameterType::Commands, "Only commands with editsScene.")
				.BlockedBy(whilePlaying)
				.Description("Run commands as one edit that one Undo takes back. If one fails, none of them changes the scene. Returns the entities named with \"as\".");

			_commands.Add("Select", [&_workspace](CommandCall& _call)
				{
					const Array<EntityId> entities = _call.GetEntities("entity");
					for (EntityId id : entities)
					{
						if (!FindEntity(_workspace.GetShownScene(), id).IsNull()) continue;
						_call.error = "there is no entity " + id.ToString();
						return false;
					}
					_workspace.SelectEntities(entities);
					return true;
				})
				.OptionalParameter("entity", ParameterType::Entities, "Without it nothing is selected.")
				.Description("Select an entity or several. The Properties window changes all of them, the gizmo moves the last one.");

			_commands.Add("CreateEntity", [&_workspace](CommandCall& _call)
				{
					return ReturnEntity(_call, CreateEntity(_workspace, _call.GetString("name"), _call.GetEntity("parent"), _call.error));
				})
				.Parameter("name", ParameterType::String)
				.OptionalParameter("parent", ParameterType::Entity, "Without it the entity is at the top level.")
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Create an entity with a Transform and select it.");

			_commands.Add("CreateCamera", [&_workspace](CommandCall& _call) { return ReturnEntity(_call, CreateCamera(_workspace, _call.error)); })
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Create an entity with a Camera at the top level and select it.");

			_commands.Add("DeleteEntity", [&_workspace](CommandCall& _call) { return DeleteEntities(_workspace, _call.GetEntities("entity"), _call.error); })
				.Label("Delete")
				.Shortcut("Del")
				.Parameter("entity", ParameterType::Entities)
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Delete an entity or several, and their children.");

			_commands.Add("DuplicateEntity", [&_workspace](CommandCall& _call)
				{
					const Array<EntityId> copies = DuplicateEntities(_workspace, _call.GetEntities("entity"), _call.error);
					if (_call.GetValue("entity").GetType() != DataValue::Type::List) return ReturnEntity(_call, copies.IsEmpty() ? EntityId{} : copies[0]);
					if (copies.IsEmpty()) return false;
					_call.result.Set("entities", WriteIds(copies));
					return true;
				})
				.Label("Duplicate")
				.Shortcut("Ctrl+D")
				.Parameter("entity", ParameterType::Entities, "An entity whose parent is in the list too is copied only with its parent.")
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Copy an entity or several with their children, put each copy after the original and select the copies. The copy of \"Box\" is named \"Box 2\". Returns \"entity\", or \"entities\" if a list was given.");

			_commands.Add("SetParent", [&_workspace](CommandCall& _call)
				{
					return SetParents(_workspace, _call.GetEntities("entity"), _call.GetEntity("parent"), _call.error);
				})
				.Parameter("entity", ParameterType::Entities, "An entity whose parent is in the list too stays with its parent.")
				.OptionalParameter("parent", ParameterType::Entity, "Without it the entity moves to the top level.")
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Make an entity or several the last children of another one. Their Transforms stay the same, so they can move in the world.");

			// 이어서 부르면 합쳐지는 것은 앞뒤에서 끊는다. 한 번 부른 것이 기록 하나다
			_commands.Add("RenameEntity", [&_workspace](CommandCall& _call)
				{
					_workspace.EndMerging();
					const bool isDone = RenameEntity(_workspace, _call.GetEntity("entity"), _call.GetString("name"), _call.error);
					_workspace.EndMerging();
					return isDone;
				})
				.Parameter("entity", ParameterType::Entity)
				.Parameter("name", ParameterType::String, "An empty text removes the name.")
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Change the name of an entity.");

			_commands.Add("SetField", [&_workspace](CommandCall& _call)
				{
					_workspace.EndMerging();
					const bool isDone = SetFields(_workspace, _call.GetEntities("entity"), _call.GetString("component"), _call.GetString("field"), _call.GetValue("value"), _call.error);
					_workspace.EndMerging();
					return isDone;
				})
				.Parameter("entity", ParameterType::Entities)
				.Parameter("component", ParameterType::String)
				.Parameter("field", ParameterType::String)
				.Parameter("value", ParameterType::Value, "Looks like the default that ListComponents gives. A Transform can have only the parts to change, and null in a list keeps that number: [null, 2, null] changes only y.")
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Change one field of a component. With several entities all of them get the value.");

			_commands.Add("AddComponent", [&_workspace](CommandCall& _call)
				{
					return AddComponents(_workspace, _call.GetEntities("entity"), _call.GetString("component"), _call.error);
				})
				.Parameter("entity", ParameterType::Entities)
				.Parameter("component", ParameterType::String)
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Add a component with its default values to an entity or several.");

			_commands.Add("RemoveComponent", [&_workspace](CommandCall& _call)
				{
					return RemoveComponents(_workspace, _call.GetEntities("entity"), _call.GetString("component"), _call.error);
				})
				.Parameter("entity", ParameterType::Entities)
				.Parameter("component", ParameterType::String)
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Remove a component from an entity or several.");

			_commands.Add("ReplaceComponent", [&_workspace](CommandCall& _call)
				{
					return ReplaceComponents(_workspace, _call.GetEntities("entity"), _call.GetString("from"), _call.GetString("to"), _call.error);
				})
				.Parameter("entity", ParameterType::Entities)
				.Parameter("from", ParameterType::String)
				.Parameter("to", ParameterType::String)
				.EditsScene()
				.BlockedBy(whilePlaying)
				.Description("Change a component into another one of its group. Fields with the same name and type keep their values.");
		}
	}

	void AddSceneCommands(EditorCommandList& _commands, Workspace& _workspace)
	{
		AddReadCommands(_commands, _workspace);
		AddPlayCommands(_commands, _workspace);
		AddEditCommands(_commands, _workspace);
	}
}
