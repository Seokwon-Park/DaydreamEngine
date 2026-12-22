#pragma once

#include "Layer.h"

namespace Daydream
{
	class LayerStack
	{
	public:
		LayerStack();
		~LayerStack();
		void PushLayer(Layer* _layer);
		void PushOverlay(Layer* _overlay);
		void PopLayer(Layer* _layer);
		void PopOverlay(Layer* _overlay);

		void Release();

		Array<Layer*>::Iterator begin() { return layers.begin(); }
		Array<Layer*>::Iterator end() { return layers.end(); }
	private:
		Array<Layer*> layers;
		UInt32 layerInsertIndex;
	};
}
