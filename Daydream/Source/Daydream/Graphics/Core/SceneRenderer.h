#pragma once

#include "RenderGraph/RenderGraph.h"
#include "RenderGraph/RenderGraphPreview.h"
#include "Daydream/Scene/Scene.h"
#include "Daydream/Graphics/Camera/Camera.h"
#include "Daydream/Graphics/Resources//Struct/RenderDataStruct.h"

namespace Daydream
{
    class AssetManager;
    class CommandRecorder;
    class FrameResources;
    class Skybox;

    struct CameraData
    {
        Transform transform;
        ViewProjectionData viewProj;
    };

    struct SceneData
    {
        const Scene* scene;
        CameraData cameraData;
        // 그릴 크기. 결과 텍스처는 이보다 클 수 있다
        UInt32 width;
        UInt32 height;
        bool isGridVisible = false;   // 높이 0인 바닥에 그리드를 그린다
        bool isAxisVisible = false;   // 원점을 지나는 월드의 X, Y, Z축을 그린다
    };

    struct SceneLightingData
    {
        Vector3 eyePos; 
        UInt32 dirLightCount = 0;
        Float32 skyIntensity = 0.0f;
        Float32 padding1 = 0.0f;
        UInt32 pointLightCount = 0;
        UInt32 spotLightCount = 0;
    };

    // Same layout as DirectionalLight, PointLight and SpotLight in Lighting.hlsli
    struct DirectionalLightData
    {
        Vector3 direction;
        Float32 intensity = 0.0f;
        Vector3 color;
        Float32 padding1 = 0.0f;
    };

    struct PointLightData
    {
        Vector3 position;
        Float32 range = 0.0f;
        Vector3 color;
        Float32 intensity = 0.0f;
    };

    struct SpotLightData
    {
        Vector3 position;
        Float32 range = 0.0f;
        Vector3 direction;
        Float32 intensity = 0.0f;
        Vector3 color;
        Float32 innerConeCos = 0.0f;
        Vector3 padding1;
        Float32 outerConeCos = 0.0f;
    };

    class SceneRenderer
    {
    public:
        SceneRenderer(RenderDevice& _device, FrameResources& _frameResources, AssetManager& _assetManager);   // all of them have to outlive this
        virtual ~SceneRenderer();

        // False if a texture, buffer or pipeline it draws with could not be created. Then it can only be destroyed.
        bool IsValid() const { return isValid; }

        virtual void RenderScene(CommandRecorder& _recorder, const SceneData& _sceneData);
        

        // 결과 텍스처는 커지기만 하므로, 왼쪽 위에서 GetDrawWidth x GetDrawHeight만큼만 이번에 그린 그림이다
        UInt32 GetDrawWidth() const { return drawWidth; }
        UInt32 GetDrawHeight() const { return drawHeight; }
        Texture2D* GetResult() const { return result.texture.Get(); };
        TextureView* GetResultView() const { return result.texture->GetDefaultSRV(); };

        Texture2D* GetShadowMap() const { return shadowMap.texture.Get(); };
        TextureView* GetShadowMapView() const { return shadowMap.texture->GetDefaultSRV(); };

        inline RenderGraph* GetRenderGraph() const { return renderGraph.Get(); }
        inline RenderGraphPreview* GetRenderGraphPreview() const { return renderGraphPreview.Get(); }
    protected:
        RenderGraphDrawList CreateDrawListFromScene(const Scene* _scene, const CameraData& _cameraData);
        Texture2D* FindPanorama(const Scene* _scene);   // nullptr if the scene has no sky. Sets the sky intensity too
        void PrepareLighting(const Scene* _scene, const CameraData& _cameraData);
        Texture2DAllocation CreateResultTexture(UInt32 _width, UInt32 _height) const;   // 만들지 못했으면 비어 있다
        // 결과 텍스처가 작으면 더 큰 것으로 바꾼다. 크거나 새것을 만들지 못하면 그대로 둔다
        void GrowResultTexture(UInt32 _width, UInt32 _height);

        RenderDevice& device;
        FrameResources& frameResources;
        AssetManager& assetManager;
        bool isValid = false;

        Texture2DAllocation result;
        UInt32 drawWidth = 1;
        UInt32 drawHeight = 1;
        Texture2DAllocation shadowMap;

        SceneLightingData lightData;
        Array<DirectionalLightData> directionalLights;
        Array<PointLightData> pointLights;
        Array<SpotLightData> spotLights;
        ViewProjectionData lightViewProj;
        ViewProjectionData cameraViewProj;
        UniquePtr<RenderGraphPreview> renderGraphPreview;
        UniquePtr<RenderGraph> renderGraph;
        UniquePtr<Skybox> skybox;

        Mesh* skyboxMesh;
    };
}
