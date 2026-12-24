#include "DaydreamPCH.h"
#include "MeshRendererComponent.h"

namespace Daydream
{
	Array<Field> GetFields(MeshRendererComponent& _renderer)
	{
		return
		{
			{ "mesh", FieldType::Mesh, &_renderer.mesh },
			{ "material", FieldType::Material, &_renderer.material },
		};
	}
}
