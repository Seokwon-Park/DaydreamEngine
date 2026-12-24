#include "DaydreamPCH.h"
#include "Model.h"

#include "Daydream/Graphics/Utility/ModelLoader.h"
#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Core/Renderer.h"

namespace Daydream
{
	Model::Model(SharedPtr<ModelData> _data)
	{
		rootNode = _data->rootNode;
	}
	Model::~Model()
	{
		meshes.Clear();
		materials.Clear();
	}
	void Model::Load(const Path & _path)
	{
		meshes.Clear();
	}

	SharedPtr<Model> Model::Create(SharedPtr<ModelData> _data)
	{
		return MakeShared<Model>(_data);
	}

	//SharedPtr<Model> Model::Create(SharedPtr<Mesh> _mesh)
	//{
	//	return MakeShared<Model>(_mesh);
	//}
}
