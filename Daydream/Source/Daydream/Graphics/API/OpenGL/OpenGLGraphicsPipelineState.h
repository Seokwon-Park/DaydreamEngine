#pragma once

#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "glad/glad.h"

namespace Daydream
{
	class OpenGLGraphicsPipelineState : public GraphicsPipelineState
	{
	public:
		OpenGLGraphicsPipelineState(GraphicsPipelineStateDesc _desc);
		virtual ~OpenGLGraphicsPipelineState();

		void BindPipelineState() const;

		//virtual SharedPtr<Material> CreateMaterial() override;
	private:
		void CreateObjects() const;

		// 이 둘은 컨텍스트끼리 공유되지 않으므로, 그리는 스레드에서 처음 쓸 때 만든다
		mutable GLuint inputLayoutID = 0;
		mutable GLuint pipeline = 0;
	};
}
