#include "DaydreamPCH.h"
#include "LayerStack.h"

namespace Daydream
{
	LayerStack::LayerStack()
	{
		layerInsertIndex = 0;
	}
	LayerStack::~LayerStack()
	{

	}
	void LayerStack::PushLayer(Layer* _layer)
	{
		layers.Insert(layerInsertIndex, _layer);
		layerInsertIndex++;
		_layer->OnAttach();
	}
	void LayerStack::PushOverlay(Layer* _overlay)
	{
		layers.Emplace(_overlay);
		_overlay->OnAttach();
	}
	void LayerStack::Release()
	{
		for (Layer* layer : layers)
		{
			layer->OnDetach();
			delete layer;
		}
	}
}