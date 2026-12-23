#pragma once

#include "Daydream/Event/Event.h"

namespace Reverie { class Context; }

namespace Daydream
{
	class Layer
	{
	public:
		Layer(const String& _name = "LayerName");
		virtual ~Layer();

		virtual void OnAttach() {}
		virtual void OnDetach() {}
		virtual void OnUpdate(Float32 _deltaTime) {}
		virtual void OnImGuiRender() {}
		virtual void OnGuiRender(Reverie::Context& _gui) {}
		virtual void OnEvent(Event& _event) {}

		inline const String& GetName() const { return debugName; }
	protected:
		String debugName;
	};
}

