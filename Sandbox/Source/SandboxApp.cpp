#include <Daydream.h>
#include "Daydream/Core/EntryPoint.h"

#include "imgui/imgui.h"

#include "Sandbox2D.h"

class Sandbox : public Daydream::Application
{
public:
	Sandbox(const Daydream::ApplicationSpecification& _specification)
		:Daydream::Application(_specification)
	{
		//AttachLayer(new ExampleLayer());
		AttachLayer(new Daydream::Sandbox2D());
	}

	virtual ~Sandbox() override
	{

	}
};

Daydream::Application* Daydream::CreateApplication()
{
	ApplicationSpecification spec;
	spec.Name = "Sandbox";
	spec.rendererAPI = RendererAPIType::DirectX12;

	return new Sandbox(spec); 
}