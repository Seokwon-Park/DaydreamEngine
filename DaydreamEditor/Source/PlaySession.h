#pragma once

#include "Daydream/Scene/UpdateList.h"

namespace Daydream
{
	// 플레이 한 번. 씬의 복사본에서 돌리고, 정지하면 이것을 통째로 지운다. 그래서 편집하던 씬은 바뀌지 않는다.
	// 플레이하는 동안만 필요한 것은 컴포넌트가 아니라 여기에 둔다. 컴포넌트는 값으로 복사된다
	class PlaySession
	{
	public:
		static constexpr Float32 MaxDeltaTime = 0.1f;   // 초. 잠깐 멈췄다가 이어질 때 물체가 한 번에 멀리 가지 않는다

		PlaySession(const Scene& _scene, const UpdateList& _updates);   // _updates는 이것보다 오래 살아야 한다
		PlaySession(const PlaySession&) = delete;
		PlaySession& operator=(const PlaySession&) = delete;

		const Scene& GetScene() const { return scene; }   // 시작할 때는 엔티티의 번호와 ID가 편집하던 씬과 같다
		void Update(Float32 _deltaTime);                  // 매 프레임 그리기 전에 부른다
	private:
		const UpdateList& updates;
		Scene scene;
	};
}
