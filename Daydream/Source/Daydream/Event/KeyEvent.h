#pragma once
#include "Event.h"

namespace Daydream 
{
	class KeyEvent : public Event
	{
	public:
		inline Int32 GetKeyCode() const { return keyCode; }
		EVENT_CLASS_CATEGORY(EventCategoryKeyboard | EventCategoryInput)
	protected:
		KeyEvent(int _keyCode)
			:keyCode(_keyCode) {}
		int keyCode;
	};

	class KeyPressedEvent : public KeyEvent
	{
	public:
		KeyPressedEvent(int _keyCode, int _reapeatCount)
			: KeyEvent(_keyCode), repeatCount(_reapeatCount) {}
		inline Int32 GetRepeatCount() const { return repeatCount; }
		String ToString() const override
		{
			return "KeyPressedEvent: " + Daydream::ToString(keyCode) + " (" + Daydream::ToString(repeatCount) + " repeats)";
		}
		EVENT_CLASS_TYPE(KeyPressed)
	private:
		Int32 repeatCount;
	};

	class KeyReleasedEvent : public KeyEvent
	{
	public:
		KeyReleasedEvent(int _keyCode)
			: KeyEvent(_keyCode) {}
		String ToString()const override
		{
			return "KeyReleasedEvent: " + Daydream::ToString(keyCode);
		}
		EVENT_CLASS_TYPE(KeyReleased)
	};

	class KeyTypedEvent : public KeyEvent
	{
	public:
		KeyTypedEvent(int _keyCode)
			: KeyEvent(_keyCode) {
		}

		String ToString() const override
		{
			return "KeyPressedEvent: " + Daydream::ToString(keyCode);
		}

		EVENT_CLASS_TYPE(KeyTyped)
	};
}

