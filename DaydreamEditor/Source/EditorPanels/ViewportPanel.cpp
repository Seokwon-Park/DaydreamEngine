#include "DaydreamPCH.h"
#include "ViewportPanel.h"

#include "AssetBrowserPanel.h"
#include "../EditorCamera.h"

namespace Daydream
{
	void ViewportPanel::SetSelectedEntity(GameEntity* _entity)
	{
		const EntityHandle handle = _entity ? _entity->GetHandle() : EntityHandle();
		if (handle != selectedEntity) gizmo.Hide();
		selectedEntity = handle;
	}

	void ViewportPanel::OnGuiRender(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Viewport", { .rect = { 60.0f, 60.0f, 960.0f, 570.0f }, .minSize = { 240.0f, 160.0f }, .padding = {}, .gap = 0.0f });
		if (!window)
		{
			isControllingCamera = false;
			gizmo.Hide();
			return;
		}

		const Reverie::WidgetId view = _gui.GetId("View");
		const Reverie::ButtonState state = _gui.ButtonBehavior(view);
		const Reverie::Rect rect = _gui.GetLayoutRect(view).value_or(Reverie::LayoutRect{}).rect;
		size = { rect.w, rect.h };
		UpdateCameraControl(_gui, view);
		UpdateGizmo(_gui, state, rect);

		const Reverie::BoxScope box(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Grow() }, view);
		_gui.SetBoxDrawing([this, image = sceneRenderer->GetResultView()->GetGuiTextureId()](Reverie::DrawList& _draw, const Reverie::Rect& _rect)
			{
				_draw.AddImage(image, _rect, GetImageUV(_rect));
				gizmo.Draw(_draw, _rect, *camera);
			});
		if (const auto dropped = Reverie::DropTarget<AssetDrag>(_gui, view, [](const AssetDrag& _drag) { return _drag.type == AssetType::Model; }))
		{
			scene->CreateGameEntityFromModel(dropped->handle);
		}
	}

	Reverie::Rect ViewportPanel::GetImageUV(const Reverie::Rect& _rect) const
	{
		const Texture2D* texture = sceneRenderer->GetResult();
		Float32 width = static_cast<Float32>(sceneRenderer->GetDrawWidth());
		Float32 height = static_cast<Float32>(sceneRenderer->GetDrawHeight());

		// 패널 크기가 막 바뀐 프레임에는 그림을 늘리거나 줄여서 보인다. 그때 그리지 않은 옆 픽셀이 섞이지 않게 한다
		if (width != _rect.w) width -= 0.5f;
		if (height != _rect.h) height -= 0.5f;
		return { 0.0f, 0.0f, width / texture->GetWidth(), height / texture->GetHeight() };
	}

	void ViewportPanel::UpdateCameraControl(Reverie::Context& _gui, Reverie::WidgetId _view)
	{
		const Reverie::InputState& input = _gui.GetInput();
		if (!input.IsDown(Reverie::MouseButton::Right))
		{
			isControllingCamera = false;
		}
		else if (input.IsPressed(Reverie::MouseButton::Right) && _gui.GetHoveredId() == _view)
		{
			isControllingCamera = true;
			_gui.SetFocus(Reverie::InvalidWidgetId);   // 글자를 치던 칸이 이동 키를 가져가지 않게 한다
		}
	}

	void ViewportPanel::UpdateGizmo(const Reverie::Context& _gui, const Reverie::ButtonState& _view, const Reverie::Rect& _rect)
	{
		GameEntity* entity = scene->IsHandleValid(selectedEntity) ? scene->GetEntity(selectedEntity) : nullptr;
		if (entity == nullptr)
		{
			gizmo.Hide();
			return;
		}

		GameEntity* parent = scene->GetEntity(entity->GetParentHandle());
		const Matrix4x4 parentWorld = parent ? parent->GetComponent<TransformComponent>()->GetWorldMatrix() : Matrix4x4();
		TransformComponent* component = entity->GetComponent<TransformComponent>();
		Transform transform = component->GetTransform();
		if (gizmo.Update(_gui.GetInput(), _view, _rect, *camera, parentWorld, transform))
		{
			component->SetTransform(transform);
		}
	}
}
