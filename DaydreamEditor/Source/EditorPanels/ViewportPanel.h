#pragma once

#include "Daydream.h"
#include "UIPanel.h"
#include "TransformGizmo.h"
#include "../Workspace.h"

namespace Daydream
{
	class EditorCamera;

	// 씬을 그린 화면. 클릭한 엔티티를 고르고 기즈모로 바꾼다. 오른쪽 버튼을 누르고 있으면 카메라를 움직인다.
	// 오른쪽 위의 큐브로 카메라가 보는 방향을 바꾼다.
	class ViewportPanel : public UIPanel
	{
	public:
		// _onPicked는 화면을 클릭해서 엔티티를 고른 뒤에 부른다. 나머지 넷은 이 패널보다 오래 살아야 한다
		ViewportPanel(Workspace& _workspace, EditorCamera* _camera, const SceneRenderer* _sceneRenderer, AssetManager& _assetManager, Function<void()> _onPicked)
			: workspace(_workspace), camera(_camera), sceneRenderer(_sceneRenderer), assetManager(_assetManager), onPicked(Move(_onPicked)) {}

		void SetGizmoMode(GizmoMode _mode) { gizmo.SetMode(_mode); }
		GizmoMode GetGizmoMode() const { return gizmo.GetMode(); }

		const Vector2& GetSize() const { return size; }   // 그릴 크기. 배율이 적용된 화면 픽셀이고 지난 프레임의 것이다. 아직 보인 적이 없으면 0이다
		bool IsControllingCamera() const { return isControllingCamera; }

		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		// 결과 텍스처에서 이번에 그린 부분
		Reverie::Rect GetImageUV(const Reverie::Rect& _pixels) const;
		void UpdateCameraControl(Reverie::Context& _gui, Reverie::WidgetId _view);
		void UpdateGizmo(const Reverie::Context& _gui, const Reverie::ButtonState& _view, const Reverie::Rect& _rect);
		void UpdatePicking(const Reverie::InputState& _input, const Reverie::ButtonState& _view, const Reverie::Rect& _rect);
		void DrawViewGizmo(Reverie::Context& _gui);
		Vector3 FindOrbitPivot() const;

		Workspace& workspace;
		EditorCamera* camera = nullptr;
		const SceneRenderer* sceneRenderer = nullptr;
		AssetManager& assetManager;
		Function<void()> onPicked;

		TransformGizmo gizmo;
		EntityId gizmoEntity;   // 기즈모가 붙어 있는 엔티티
		Optional<Vector3> orbitPivot;   // 큐브를 끄는 동안 카메라가 도는 중심
		Vector2 size;
		bool isControllingCamera = false;
		Optional<Reverie::Vec2> pickStart;   // 엔티티를 고르려고 누른 곳. 기즈모를 잡았으면 비어 있다
	};
}
