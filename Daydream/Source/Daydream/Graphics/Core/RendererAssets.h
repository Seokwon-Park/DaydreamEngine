#pragma once

namespace Daydream
{
	class Mesh;
	class ShaderPipeline;
	class Texture2D;

	// The built-in assets the renderer itself draws with.
	// Engine finds them and hands them over, so that the renderer does not have to know AssetManager.
	struct RendererAssets
	{
		ShaderPipeline* equirectangularPipeline = nullptr;
		ShaderPipeline* irradiancePipeline = nullptr;
		ShaderPipeline* prefilterPipeline = nullptr;
		ShaderPipeline* brdfPipeline = nullptr;
		ShaderPipeline* resizePipeline = nullptr;

		Mesh* quadMesh = nullptr;
		Mesh* boxMesh = nullptr;

		Texture2D* defaultSky = nullptr;
	};
}
