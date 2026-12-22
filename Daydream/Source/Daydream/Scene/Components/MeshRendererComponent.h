#pragma once

#include "Component.h"
#include "Daydream/Core/UUID.h"
#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	class MeshRendererComponent : public Component
	{
	public:
		DEFINE_COMPONENT_NAME(MeshRendererComponent);

		MeshRendererComponent();
		virtual ~MeshRendererComponent();

		virtual void Init() override;
		virtual void Update(Float32 _deltaTime) override;

		virtual void OnPropertyChanged() override {};

		inline void SetMesh(const AssetHandle _meshHandle) { meshHandle = _meshHandle; }
		inline AssetHandle GetMeshHandle() { return meshHandle; }
		inline void SetMaterial(const AssetHandle _materialHandle) { materialHandle = _materialHandle; }
		inline AssetHandle GetMaterialHandle() { return materialHandle; }

		inline ConstantBuffer* GetWorldMatrixConstantBuffer() { return worldMatrixConstantBuffer.Get(); }
		ConstantBuffer* GetEntityHandleConstantBuffer() { return entityHandleConstantBuffer.Get(); }

		//void Render();
		//void RenderMeshOnly();
		//void RenderDepth();

		REFLECT_START()
			ADD_PROPERTY(FieldType::Mesh, meshHandle)
			ADD_PROPERTY(FieldType::Material, materialHandle)
		REFLECT_END()
	protected:

	private:
		AssetHandle meshHandle;
		AssetHandle materialHandle;

		UniquePtr<ConstantBuffer> worldMatrixConstantBuffer;
		UniquePtr<ConstantBuffer> entityHandleConstantBuffer;
	};
}
