#pragma once

#include "EditorCommandList.h"

namespace Daydream
{
	// "as"로 이름을 붙인 엔티티들
	class EntityNames
	{
	public:
		const String* Find(StringView _name) const;   // 엔티티의 ID. 없으면 nullptr
		void Add(const String& _name, const String& _id);
	private:
		struct NamedEntity
		{
			String name;
			String id;
		};

		Array<NamedEntity> entities;
	};

	// JSON으로 적은 명령 하나. 스크립트의 한 줄이나 Group 안의 하나다.
	//
	//	{ "do": "CreateEntity", "name": "Box", "as": "box" }
	//
	// "do"는 명령의 이름이고 나머지는 인자다. "as"는 명령이 돌려준 엔티티에 이름을 붙인다. 다음 명령부터 "@box"로 쓴다
	struct CommandStep
	{
		String command;
		DataValue arguments = DataValue::MakeObject();
		String resultName;   // "as"

		bool Read(const DataValue& _data, String& _outError);
		bool ReadLine(StringView _json, String& _outError);   // JSON 한 줄
		// 실패하면 이유를 _call.error에 쓴다. 다 끝나면 NameResult를 부른다. 명령이 finish를 남겼으면 그 뒤다
		bool Run(const EditorCommandList& _commands, EntityNames& _names, CommandCall& _call) const;
		bool NameResult(EntityNames& _names, CommandCall& _call) const;
	};
}
