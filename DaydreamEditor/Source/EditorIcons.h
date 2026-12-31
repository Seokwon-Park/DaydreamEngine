#pragma once

#include "Daydream.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	// 에디터가 쓰는 아이콘. 그림 파일이 아니라 선으로 그리므로 크기나 화면 배율이 달라도 흐려지지 않고, 색은 테마를 따른다.
	// 모두 16칸 격자에 굵기 1칸인 선으로 그린다. 새 아이콘도 이 규칙을 따라야 같은 묶음으로 보인다.
	enum class EditorIcon
	{
		Folder,
		File,       // 종류를 모르는 파일
		Texture,
		Scene,
		Model,
		Material,
		Shader,
		MinimizeWindow,
		MaximizeWindow,
		RestoreWindow,   // 최대화한 창을 원래 크기로
		CloseWindow,
		Save,
		Undo,
		Redo,
		HideGizmo,       // 화살표. 고르기만 한다
		MoveGizmo,
		RotateGizmo,
		ScaleGizmo,
		Play,
		Stop,
	};

	EditorIcon GetAssetIcon(AssetType _type);
	StringView GetAssetTypeName(AssetType _type);   // 화면에 보이는 이름. 에셋이 아니면 "File"
	// 종류마다 다른 색. 에셋이 아니면 회색이다
	Reverie::Color GetAssetColor(AssetType _type);

	// _size는 16의 배수여야 선이 픽셀에 맞는다
	void DrawIcon(Reverie::Context& _gui, EditorIcon _icon, Float32 _size, Reverie::Color _color);
}
