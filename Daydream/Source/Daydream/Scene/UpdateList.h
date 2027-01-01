#pragma once

#include "Scene.h"

namespace Daydream
{
	// What an update function gets. Valid only while the function runs.
	class UpdateContext
	{
	public:
		Scene& scene;
		Float32 deltaTime;   // in seconds

		// A function that is called for each entity must not create or destroy entities, or add or remove components, by itself.
		// It asks for that here. The changes are made in this order when the function has been called for all entities, before the next one of the list.
		void Defer(Function<void(Scene&)> _change) const { changes.Add(Move(_change)); }
		void Destroy(Entity _entity) const;   // Defers it. The children too. Does nothing if it is dead by then

	private:
		friend class UpdateList;
		UpdateContext(Scene& _scene, Float32 _deltaTime, Array<Function<void(Scene&)>>& _changes) : scene(_scene), deltaTime(_deltaTime), changes(_changes) {}

		Array<Function<void(Scene&)>>& changes;
	};

	// The functions that move a playing scene, called every frame in the order they were added.
	// The program creates one, adds its own functions and passes it to whoever plays scenes:
	//
	//   void UpdateFollower(const UpdateContext& _context, const FollowerComponent& _me, TransformComponent& _transform);
	//   void UpdateBullet(const UpdateContext& _context, Entity _entity, BulletComponent& _me);
	//   void CheckBallCollisions(const UpdateContext& _context);
	//
	//   updates.Add(UpdateFollower);        // for each entity that has both components
	//   updates.Add(UpdateBullet);          // the same, and it gets the entity too
	//   updates.Add(CheckBallCollisions);   // once a frame, because it asks for no components
	//
	// The order of the entities is not defined. The references to components are good only inside the function:
	// remember the Entity and find the component again in the next frame.
	class UpdateList
	{
	public:
		template<typename... Ts>
		void Add(void (*_function)(const UpdateContext&, Ts&...))
		{
			if constexpr (sizeof...(Ts) == 0)
			{
				functions.Add(_function);
			}
			else
			{
				functions.Add([_function](const UpdateContext& _context)
					{
						_context.scene.store.ForEach<std::remove_const_t<Ts>...>([&](Entity, auto&... _components) { _function(_context, _components...); });
					});
			}
		}

		template<typename... Ts>
		void Add(void (*_function)(const UpdateContext&, Entity, Ts&...))
		{
			static_assert(sizeof...(Ts) > 0, "A function that takes an Entity has to take a component too.");
			functions.Add([_function](const UpdateContext& _context)
				{
					_context.scene.store.ForEach<std::remove_const_t<Ts>...>([&](Entity _entity, auto&... _components) { _function(_context, _entity, _components...); });
				});
		}

		template<typename F>
		void Add(F)
		{
			static_assert(sizeof(F) == 0, "It has to be a function like void Update(const UpdateContext&, Entity, SomeComponent&, const OtherComponent&). Entity and the components are optional.");
		}

		// Doesn't update the world transforms.
		void Run(Scene& _scene, Float32 _deltaTime) const;

	private:
		Array<Function<void(const UpdateContext&)>> functions;
	};

	void AddEngineUpdates(UpdateList& _updates);
}
