#pragma once

#include "RenderGraph/RenderGraph.h"
#include "Daydream/Scene/Scene.h"
#include "Daydream/Graphics/Camera/Camera.h"
#include "Daydream/Graphics/Resources//Struct/RenderDataStruct.h"

namespace Daydream
{
    class LightComponent;

    struct CameraData
    {
        Transform transform;
        ViewProjectionData viewProj;
    };

    struct SceneData
    {
        Scene* scene;
        CameraData cameraData;
        UInt32 width;
        UInt32 height;
    };

    struct SceneLightingData
    {
        DirectionalLight dirLights[2] = {};
        PointLight pointLights[4] = {};
        SpotLight spotLights[4] = {};
        Vector3 eyePos; 
        UInt32 dirLightCount = 0;
        Float32 skyIntensity = 0.0f;
        Float32 padding1 = 0.0f;
        UInt32 pointLightCount = 0;
        UInt32 spotLightCount = 0;
    };

    class SceneRenderer
    {
    public:
        SceneRenderer();
        virtual ~SceneRenderer();

        virtual void RenderScene(const SceneData& _sceneData);
        

        Texture2D* GetResult() const { return result.texture.Get(); };
        TextureView* GetResultView() const { return result.texture->GetDefaultSRV(); };

        Texture2D* GetShadowMap() const { return shadowMap.texture.Get(); };
        TextureView* GetShadowMapView() const { return shadowMap.texture->GetDefaultSRV(); };

        inline RenderGraph* GetRenderGraph() const { return renderGraph.Get(); }
    protected:
        RenderGraphDrawList CreateDrawListFromScene(Scene* _scene, const CameraData& _cameraData);
        void PrepareSky(Scene* _scene);
        void PrepareLighting(Scene* _scene, const CameraData& _cameraData);
        void ValidateResultTexture(UInt32 width, UInt32 height);

        LightComponent* GetLightComponent() const { return mainLightComponent; }

        LightComponent* mainLightComponent = nullptr;
        bool hasTooManyLights = false;   // 넘친 동안 프레임마다 경고하지 않으려고 기억한다

        Texture2DAllocation result;
        Texture2DAllocation shadowMap;

        SceneLightingData lightData;
        ViewProjectionData lightViewProj;
        ViewProjectionData cameraViewProj;
        UniquePtr<RenderGraph> renderGraph;

        Mesh* skyboxMesh;
    };
}
