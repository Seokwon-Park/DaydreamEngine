#include "DaydreamPCH.h"
#include "PlaySession.h"

#include "Daydream/Scene/Components/TransformComponent.h"

namespace Daydream
{
	PlaySession::PlaySession(const Scene& _scene)
		: scene(_scene)
	{
	}

	void PlaySession::Update()
	{
		UpdateWorldTransforms(scene);   // 무엇이 엔티티를 움직이든 그 뒤에 한다
	}
}
