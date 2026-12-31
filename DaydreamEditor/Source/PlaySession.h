#pragma once

#include "Daydream/Scene/Scene.h"

namespace Daydream
{
	// 플레이 한 번. 씬의 복사본에서 돌리고, 정지하면 이것을 통째로 지운다. 그래서 편집하던 씬은 바뀌지 않는다.
	// 플레이하는 동안만 필요한 것은 컴포넌트가 아니라 여기에 둔다. 컴포넌트는 값으로 복사된다
	class PlaySession
	{
	public:
		explicit PlaySession(const Scene& _scene);
		PlaySession(const PlaySession&) = delete;
		PlaySession& operator=(const PlaySession&) = delete;

		const Scene& GetScene() const { return scene; }   // 엔티티의 번호와 ID가 편집하던 씬과 같다
		void Update();                                    // 매 프레임 그리기 전에 부른다
	private:
		Scene scene;
	};
}
