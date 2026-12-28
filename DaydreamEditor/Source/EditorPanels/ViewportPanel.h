#pragma once

#include "Daydream.h"
#include "UIPanel.h"
#include "TransformGizmo.h"

namespace Daydream
{
	class EditorCamera;

	// 씬을 그린 화면. 오른쪽 버튼을 누르고 있으면 카메라를 움직이고, 고른 엔티티를 기즈모로 바꾼다.
	class ViewportPanel : public UIPanel
	{
	public:
		// 넷 다 이 패널보다 오래 살아야 한다
		ViewportPanel(Scene* _scene, const EditorCamera* _camera, const SceneRenderer* _sceneRenderer, AssetManager& _assetManager)
			: scene(_scene), camera(_camera), sceneRenderer(_sceneRenderer), assetManager(_assetManager) {}

		void SetSelectedEntity(Entity _entity);
		void SetGizmoMode(GizmoMode _mode) { gizmo.SetMode(_mode); }

		const Vector2& GetSize() const { return size; }   // 그릴 크기. 배율이 적용된 화면 픽셀이고 지난 프레임의 것이다. 아직 보인 적이 없으면 0이다
		bool IsControllingCamera() const { return isControllingCamera; }

		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		// 결과 텍스처에서 이번에 그린 부분
		Reverie::Rect GetImageUV(const Reverie::Rect& _pixels) const;
		void UpdateCameraControl(Reverie::Context& _gui, Reverie::WidgetId _view);
		void UpdateGizmo(const Reverie::Context& _gui, const Reverie::ButtonState& _view, const Reverie::Rect& _rect);

		Scene* scene = nullptr;
		const EditorCamera* camera = nullptr;
		const SceneRenderer* sceneRenderer = nullptr;
		AssetManager& assetManager;
		Entity selectedEntity;

		TransformGizmo gizmo;
		Vector2 size;
		bool isControllingCamera = false;
	};
}
