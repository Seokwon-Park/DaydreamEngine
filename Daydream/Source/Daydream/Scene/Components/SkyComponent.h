#pragma once

#include "Component.h"
#include "Daydream/Core/UUID.h"

namespace Daydream
{
	// The sky of a scene: the background and the light that comes from it.
	// A scene without one has neither. If there are several, the first one is used.
	class SkyComponent : public Component
	{
	public:
		DEFINE_COMPONENT_NAME(SkyComponent);

		virtual void Init() override;
		virtual void Update(Float32 _deltaTime) override {}

		virtual void OnPropertyChanged() override;

		inline void SetPanorama(AssetHandle _panorama) { panorama = _panorama; }
		inline AssetHandle GetPanorama() const { return panorama; }
		inline Float32 GetIntensity() const { return intensity; }

		REFLECT_START()
			ADD_PROPERTY(FieldType::Texture, panorama)
			ADD_PROPERTY(FieldType::Float, intensity)
		REFLECT_END()
	private:
		AssetHandle panorama; // 2:1 texture
		Float32 intensity = 1.0f;
	};
}
