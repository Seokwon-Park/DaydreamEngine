#include <Daydream.h>
#include <Daydream/Core/EntryPoint.h>

#include "EditorLayer.h"

namespace Daydream
{
	class EditorApplication : public Application
	{
	public:
		EditorApplication(const Daydream::ApplicationSpecification& _spec)
			:Daydream::Application(_spec)
		{
		}

		virtual bool Init() override
		{
			// 콘솔 패널이 초기화 로그도 받을 수 있게 먼저 만든다
			UniquePtr<EditorLayer> editorLayer = MakeUnique<EditorLayer>();
			if (!Application::Init())
			{
				return false;
			}
			AttachLayer(editorLayer.Release());
			//Application::GetMainWindow().ReleaseContext();
			return true;
		}
	};

	Application* CreateApplication() 
	{
		ApplicationSpecification spec;
		spec.Name = "Daydream Engine Editor";
		spec.WorkingDirectory = "../Lab";
		spec.rendererAPI = RendererAPIType::OpenGL;
		return new EditorApplication(spec);
	}
}