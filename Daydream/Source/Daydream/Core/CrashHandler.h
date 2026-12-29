#pragma once

namespace Daydream
{
	constexpr int CrashExitCode = 4;

	// 이 뒤로 죽으면 Windows와 CRT의 오류 창을 띄우지 않고, 이유를 표준 오류에 쓴 뒤 CrashExitCode로 끝낸다.
	// 사람 없이 돌리는 실행이 창 앞에서 멈추지 않게 한다. 디버거를 붙였으면 전처럼 디버거가 먼저 멈춘다.
	// 메모리가 깨져서 Windows가 바로 끝내는 경우는 종료 코드가 다르다. 그때도 창은 뜨지 않는다
	void ExitOnCrash();
}
