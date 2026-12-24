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
			UniquePtr<ConsolePanel> consolePanel = MakeUnique<ConsolePanel>();
			if (!Application::Init())
			{
				return false;
			}
			// 메인 창에는 ImGui 창이 없으므로 메인 창의 키 입력을 ImGui가 막지 않게 한다
			GetImGuiLayer()->BlockEvents(false);
			AttachLayer(new EditorLayer(std::move(consolePanel), GetMainWindow(), [this]() { RequestExit(); }));
			return true;
		}
	};

	Application* CreateApplication() 
	{
		ApplicationSpecification spec;
		spec.Name = "Daydream Engine Editor";
		spec.rendererAPI = RendererAPIType::OpenGL;
		return new EditorApplication(spec);
	}
}