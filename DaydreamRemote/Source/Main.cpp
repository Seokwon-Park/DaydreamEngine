#include "DaydreamPCH.h"
#include "Remote.h"

#include <fcntl.h>
#include <io.h>

int main(int argc, char** argv)
{
	// 답은 UTF-8이다. 콘솔에 바로 보일 때만 바꾸고, 콘솔은 끝난 뒤에도 남으므로 되돌린다
	const UINT oldCodePage = GetConsoleOutputCP();
	const bool isConsole = _isatty(_fileno(stdout)) != 0;
	if (isConsole) SetConsoleOutputCP(CP_UTF8);
	else _setmode(_fileno(stdout), _O_BINARY);   // 받는 프로그램에는 \r을 넣지 않는다

	const int exitCode = Daydream::RunRemote(argc, argv, {});
	if (isConsole) SetConsoleOutputCP(oldCodePage);
	return exitCode;
}
