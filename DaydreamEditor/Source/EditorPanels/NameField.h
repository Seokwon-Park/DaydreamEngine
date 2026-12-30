#pragma once

#include <string_view>

#include "../Workspace.h"

#include "ReverieGUI/Widgets.h"

namespace Daydream
{
	// 엔티티의 이름을 고치는 칸. 치는 대로 바뀌고, 칸에서 나갈 때까지 실행 취소 기록 하나가 된다. Esc를 누르면 처음 이름으로 돌아간다
	Reverie::InputTextResult DrawNameField(Reverie::Context& _gui, std::string_view _label, Workspace& _workspace, EntityId _entity);
}
