#pragma once

#include "DreamECS/Entity.h"

namespace Daydream
{
	using DreamECS::Entity;

	class Scene;

	class GameEntity
	{
	public:
		GameEntity();
		~GameEntity();

		// 이름
		inline const String& GetName() const { return name; }
		inline void SetName(const String& _name) { name = _name; }

		// 씬
		inline Scene* GetScene() const { return scene; }
		inline void SetScene(Scene* _scene) { scene = _scene; }

		// 자신의 핸들을 설정하고 가져오는 함수
		inline Entity GetHandle() const { return handle; }
		inline void SetHandle(Entity _handle) { handle = _handle; }

		bool IsValid() const { return !handle.IsNull(); }

		Entity GetParentHandle() const { return parentHandle; }
		bool HasParent() const { return !parentHandle.IsNull(); }

		void SetParent(Entity _parentHandle);
		void RemoveParent();

		// 자식 핸들 목록을 반환
		const Array<Entity>& GetChildrenHandles() const { return childrenHandles; }

		void ResetSelf();

	protected:

	private:
		// 자식 추가/제거
		void AddChildInternal(Entity _childHandle);
		void DetachChildInternal(Entity _childHandle);

		//Target is Descendant of this Entity
		bool IsDescendant(GameEntity* _target);
		
		// 객체의 이름(에디터에 표시될 이름)
		String name;

		Scene* scene;
		Entity handle;

		Entity parentHandle;
		Array<Entity> childrenHandles;

	};
}

