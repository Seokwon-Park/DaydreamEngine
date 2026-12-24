#pragma once

namespace Daydream
{
	using MouseCode = UInt16;

	namespace Mouse
	{
		enum : MouseCode {
			// 번호는 GLFW에서 쓰던 것을 그대로 둔다. Liminal의 번호는 LiminalWindow.cpp가 이것으로 바꾼다
			Button0 = 0,
			Button1 = 1,
			Button2 = 2,
			Button3 = 3,
			Button4 = 4,
			Button5 = 5,
			Button6 = 6,
			Button7 = 7,

			ButtonLast = Button7,
			ButtonLeft = Button0,
			ButtonRight = Button1,
			ButtonMiddle = Button2
		};
	}
}