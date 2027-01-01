#include "DaydreamPCH.h"
#include "ViewportPanel.h"

#include "AssetBrowserPanel.h"
#include "../Commands.h"
#include "../EditorCamera.h"
#include "../Picking.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 MaxClickDistance = 4.0f;   // 누른 뒤에 이보다 멀리 끌면 클릭이 아니다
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
		const Reverie::Rect pixels = _gui.GetPixelGrid().ToPixels(rect);
		size = { pixels.w, pixels.h };
		UpdateCameraControl(_gui, view);
		UpdateGizmo(_gui, state, rect);
		UpdatePicking(_gui.GetInput(), state, rect);

		const Reverie::BoxScope box(_gui,
			{
				.width = Reverie::Size::Grow(),
				.height = Reverie::Size::Grow(),
				.padding = Reverie::Padding::All(8.0f),
				.alignX = Reverie::Align::End,
				.style = { .clip = true },
			}, view);
		_gui.SetBoxDrawing([this, image = sceneRenderer->GetResultView()->GetGuiTextureId()](Reverie::DrawList& _draw, const Reverie::Rect& _rect)
			{
				_draw.AddImage(image, _rect, GetImageUV(_draw.GetPixelGrid().ToPixels(_rect)));
				gizmo.Draw(_draw, _rect, *camera);
			});
		if (const auto dropped = Reverie::DropTarget<AssetDrag>(_gui, view, [this](const AssetDrag& _drag) { return _drag.type == AssetType::Model && !workspace.IsPlaying(); }))
		{
			String error;
			if (CreateEntityFromModel(workspace, assetManager, dropped->handle, error).IsNull()) DAYDREAM_ERROR("Could not create the model: {}", error);
		}
		DrawViewGizmo(_gui);
	}

	Reverie::Rect ViewportPanel::GetImageUV(const Reverie::Rect& _pixels) const
	{
		const Texture2D* texture = sceneRenderer->GetResult();
		Float32 width = static_cast<Float32>(sceneRenderer->GetDrawWidth());
		Float32 height = static_cast<Float32>(sceneRenderer->GetDrawHeight());

		// 패널 크기가 막 바뀐 프레임에는 그림을 늘리거나 줄여서 보인다. 그때 그리지 않은 옆 픽셀이 섞이지 않게 한다
		if (width != _pixels.w) width -= 0.5f;
		if (height != _pixels.h) height -= 0.5f;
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

	void ViewportPanel::DrawViewGizmo(Reverie::Context& _gui)
	{
		const Reverie::ViewGizmoState state = Reverie::ViewGizmo(_gui, "Camera", { .right = camera->GetRight(), .up = camera->GetUp(), .forward = camera->GetForward() });
		if (state.direction) camera->StartOrbit(FindOrbitPivot(), *state.direction);

		if (!state.held) orbitPivot = {};
		if (state.orbit == Reverie::Vec2()) return;
		if (!orbitPivot) orbitPivot = FindOrbitPivot();
		Vector3 rotation = camera->GetRotation();
		rotation.x = Math::Clamp(rotation.x + Math::RadianToDegree(state.orbit.y), -90.0f, 90.0f);
		rotation.y += Math::RadianToDegree(state.orbit.x);
		camera->Orbit(*orbitPivot, rotation);
	}

	Vector3 ViewportPanel::FindOrbitPivot() const
	{
		// 화면이 갑자기 옮겨 가지 않게 늘 화면의 가운데에 두고, 거리만 고른 엔티티에 맞춘다. 고른 것이 없으면 원점에 맞춘다
		const Scene& scene = workspace.GetShownScene();
		const WorldTransformComponent* selected = scene.store.Find<WorldTransformComponent>(FindEntity(scene, workspace.GetSelection()));
		const Vector3 target = selected != nullptr ? Matrix4x4::TransformPosition(Vector3(), selected->matrix) : Vector3();
		const Float32 distance = Vector3::Dot(target - camera->GetPosition(), camera->GetForward());
		return camera->GetPosition() + camera->GetForward() * (distance >= 1.0f ? distance : 10.0f);
	}

	void ViewportPanel::UpdateGizmo(const Reverie::Context& _gui, const Reverie::ButtonState& _view, const Reverie::Rect& _rect)
	{
		const EntityId selection = workspace.GetSelection();
		if (selection != gizmoEntity) gizmo.Hide();
		gizmoEntity = selection;

		const Scene& scene = workspace.GetShownScene();
		const Entity entity = FindEntity(scene, selection);
		const TransformComponent* transform = scene.store.Find<TransformComponent>(entity);
		if (transform == nullptr || workspace.IsPlaying())
		{
			gizmo.Hide();
			return;
		}

		const WorldTransformComponent* parent = scene.store.Find<WorldTransformComponent>(GetParent(scene, entity));
		Transform local = transform->local;
		if (!gizmo.Update(_gui.GetInput(), _view, _rect, *camera, parent != nullptr ? parent->matrix : Matrix4x4(), local)) return;

		workspace.SetEditSource(GetEditingWidget(_gui));
		String error;
		const DataValue value = WriteField({ "local", FieldType::Transform, &local });
		if (!SetField(workspace, selection, "Transform", "local", value, error)) DAYDREAM_ERROR("Could not move the entity: {}", error);
	}

	void ViewportPanel::UpdatePicking(const Reverie::InputState& _input, const Reverie::ButtonState& _view, const Reverie::Rect& _rect)
	{
		if (_input.IsPressed(Reverie::MouseButton::Left))
		{
			pickStart.Reset();
			if (_view.hovered && !gizmo.IsUsed() && !isControllingCamera) pickStart = _input.mousePosition;
		}
		if (!_view.clicked || !pickStart) return;

		const Reverie::Vec2 mouse = _input.mousePosition;
		const bool isClick = Reverie::Vec2::Distance(mouse, *pickStart) <= MaxClickDistance;
		pickStart.Reset();
		if (!isClick || _rect.IsEmpty()) return;

		const Ray ray = camera->GetRay({ (mouse.x - _rect.x) / _rect.w * 2.0f - 1.0f, 1.0f - (mouse.y - _rect.y) / _rect.h * 2.0f });
		const EntityId picked = FindEntityOnRay(workspace.GetShownScene(), ray, camera->GetFarPlane(), [this](const MeshRendererComponent& _renderer) -> const MeshShape*
			{
				const Mesh* mesh = assetManager.GetAsset<Mesh>(_renderer.mesh);
				return mesh != nullptr && assetManager.GetAsset<Material>(_renderer.material) != nullptr ? &mesh->GetShape() : nullptr;
			});
		// Ctrl이나 Shift를 누르고 있으면 넣거나 뺀다. 빈 곳이면 그대로 둔다
		const Reverie::KeyModifiers modifiers = _input.mouseModifiers;
		if (!modifiers.ctrl && !modifiers.shift) workspace.Select(picked);
		else if (!picked.IsNull()) workspace.ToggleSelection(picked);
		onPicked();
	}
}
