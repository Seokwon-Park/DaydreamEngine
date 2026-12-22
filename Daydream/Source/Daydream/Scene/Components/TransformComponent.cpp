#include "DaydreamPCH.h"
#include "TransformComponent.h"

#include "Daydream/Scene/GameEntity/GameEntity.h"

namespace Daydream
{
	TransformComponent::TransformComponent()
	{
	}
	TransformComponent::~TransformComponent()
	{
	}
	void TransformComponent::Init()
	{
	}

	void TransformComponent::Update(Float32 _deltaTime)
	{

	}

	void TransformComponent::OnPropertyChanged()
	{
		SetDirty();
	}

	const Matrix4x4& TransformComponent::GetWorldMatrix() const
	{
		if (isDirty)
		{
			Matrix4x4 localMat = transform.GetLocalMatrix();

			if (parent)
			{
				worldMatrix = localMat * parent->GetWorldMatrix();
			}
			else
			{
				// 최상위 루트 오브젝트인 경우
				worldMatrix = localMat;
			}

			isDirty = false;
		}
		return worldMatrix;
	}

	void TransformComponent::SetParent(TransformComponent* _newParent)
	{
		if (parent)
		{
			const UInt32 index = parent->childs.Find(this);
			if (index != Array<TransformComponent*>::InvalidIndex) parent->childs.RemoveAt(index);
		}

		parent = _newParent;

		if (parent)
		{
			parent->childs.Add(this);
		}

		SetDirty();
	}

	void TransformComponent::SetDirty()
	{
		isDirty = true;

		for (auto child : childs)
		{
			child->SetDirty();
		}
	}
}
