#pragma once

#include "Base/Wrappers.h"

namespace Daydream
{
	// 같은 컴퓨터에서 같은 사용자가 실행한 두 프로그램이 글자를 한 줄씩 주고받는다. 네트워크는 쓰지 않는다.
	// Windows는 이름 있는 파이프, 나머지는 유닉스 소켓이다. OS별 코드는 Platform/OS*/에 있다.
	//
	// Wait 말고는 기다리지 않는다. 프레임마다 Update를 부르고, ReadLine이 false를 돌려줄 때까지 읽으면 된다
	class LocalConnection
	{
	public:
		static constexpr UInt32 MaxLineSize = 16 * 1024 * 1024;   // 줄 바꿈은 빼고 센다. 더 긴 줄이 오면 끊는다

		LocalConnection();
		~LocalConnection();
		LocalConnection(const LocalConnection&) = delete;
		LocalConnection& operator=(const LocalConnection&) = delete;

		// LocalServer가 연 이름에 연결한다. 받는 쪽이 바쁘면 2초까지 기다린다
		bool Connect(StringView _name, String& _outError);
		void Close();            // 아직 보내지 못한 것은 버린다. 이미 받은 줄은 읽을 수 있다
		bool IsOpen() const;     // 상대가 끊어도 false가 된다. 그때도 받은 줄이 남아 있을 수 있다

		void Update();           // 도착한 것을 받고, 남은 것을 보낸다
		void Wait(UInt32 _milliseconds);   // Update가 할 일이 생기거나 시간이 지날 때까지 멈춘다

		bool ReadLine(String& _outLine);    // 다 도착한 줄이 없으면 false
		bool WriteLine(StringView _line);   // 줄 바꿈이 들어 있으면 안 된다. 끊겼거나 너무 길면 false
		bool IsSending() const { return isSending; }   // 상대가 받지 않아서 남은 것이 있다. Update할 때 바뀐다

		// 두 클래스가 쓰는 이름. 영문자, 숫자, -, _로 32글자까지
		static bool CheckName(StringView _name, String& _outError);

	private:
		friend class LocalServer;
		struct Channel;   // OS가 준 것

		static constexpr UInt32 MaxReceiveSize = 1024 * 1024;   // 한 번의 Update에서 받는 양. 상대가 쉬지 않고 보내도 돌아온다

		void Reset();     // 끊고, 받은 것도 지운다
		bool Receive();   // 도착한 것을 received에 더한다. 끊겼으면 false
		void Send();      // unsent를 보낼 수 있는 만큼 보내고 isSending을 정한다
		String::SizeType FindLineEnd();

		UniquePtr<Channel> channel;
		String received;
		String::SizeType readPosition = 0;     // received에서 여기까지는 ReadLine으로 가져갔다
		String::SizeType searchPosition = 0;   // 여기까지는 줄 바꿈이 없다
		String unsent;
		bool isSending = false;
	};
}
