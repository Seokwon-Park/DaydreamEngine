#pragma once

#include <Daydream.h>

namespace Daydream
{
	class Sandbox2D : public Layer
	{
	public:
		Sandbox2D();
		virtual ~Sandbox2D() = default;

		virtual void OnUpdate(Float32 _deltaTime) override;
		virtual void OnImGuiRender() override;

	private:
		UniquePtr<VertexBuffer> squareVB;
		UniquePtr<VertexBuffer> squareVB2;
		UniquePtr<IndexBuffer> squareIB;
		UniquePtr<IndexBuffer> squareIB2;
		UniquePtr<ConstantBuffer> viewProjMat;
		UniquePtr<Texture2D> texture;
		UniquePtr<Texture2D> texture2;

		SharedPtr<Shader> vs;
		SharedPtr<Shader> ps;

		SharedPtr<Shader> vs3d;
		SharedPtr<Shader> ps3d;

		SharedPtr<GraphicsPipelineState> pso;
		SharedPtr<GraphicsPipelineState> pso3d;
		SharedPtr<RenderGraphPass> renderPass;

		SharedPtr<Material> material;
		SharedPtr<Material> material3d;
		SharedPtr<Framebuffer> framebuffer;

		SharedPtr<Mesh> mesh;
		SharedPtr<Model> model;

		//OrthographicCamera camera = OrthographicCamera(-1.6f, 1.6f, -0.9f, 0.9f);
		Matrix4x4 cameraPos;
	};
}

