#include "DaydreamPCH.h"
#include "PlaySession.h"

#include "Daydream/Scene/Components/TransformComponent.h"

namespace Daydream
{
	PlaySession::PlaySession(const Scene& _scene, const UpdateList& _updates)
		: updates(_updates), scene(_scene)
	{
		UpdateWorldTransforms(scene);   // 첫 업데이트에서도 월드 위치를 읽을 수 있게 한다
	}

	void PlaySession::Update(Float32 _deltaTime)
	{
		updates.Run(scene, Math::Min(_deltaTime, MaxDeltaTime));
		UpdateWorldTransforms(scene);   // 무엇이 엔티티를 움직이든 그 뒤에 한다
	}
}
