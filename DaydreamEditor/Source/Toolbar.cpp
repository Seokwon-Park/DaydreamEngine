#include "DaydreamPCH.h"
#include "Toolbar.h"

namespace Daydream
{
	void Toolbar::AddGroup(const String& _name, Array<ToolbarButton> _buttons)
	{
		groups.Add({ _name, Move(_buttons) });
	}

	void Toolbar::AddCommands(EditorCommandList& _commands)
	{
		for (UInt32 i = 0; i < groups.Size(); i++)
		{
			_commands.Add(GetCommandName(groups[i]), [this, i] { groups[i].isVisible = !groups[i].isVisible; })
				.Label(groups[i].name)
				.CheckedIf([this, i] { return groups[i].isVisible; })
				.Description("Show or hide the " + groups[i].name + " buttons under the menu bar.");
		}
	}

	void Toolbar::SetHiddenGroups(const Array<String>& _names)
	{
		for (Group& group : groups)
		{
			group.isVisible = true;
			for (const String& name : _names) group.isVisible = group.isVisible && name != group.name;
		}
	}

	Array<String> Toolbar::GetHiddenGroups() const
	{
		Array<String> names;
		for (const Group& group : groups)
		{
			if (!group.isVisible) names.Add(group.name);
		}
		return names;
	}
}
