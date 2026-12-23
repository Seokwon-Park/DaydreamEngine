#pragma once

#include "Event.h"

namespace Daydream
{
	class MouseMovedEvent : public Event
	{
	public:
		MouseMovedEvent(float _mouseX, float _mouseY)
			:mouseX(_mouseX), mouseY(_mouseY) {}
		inline Float32 GetX() const { return mouseX; }
		inline Float32 GetY() const { return mouseY; }
		String ToString() const override
		{
			return "MouseMovedEvent: " + Daydream::ToString(mouseX) + ", " + Daydream::ToString(mouseY);
		}
		EVENT_CLASS_TYPE(MouseMoved)
		EVENT_CLASS_CATEGORY(EventCategoryMouse | EventCategoryInput)
	private:
		Float32 mouseX, mouseY;
	};
	class MouseScrolledEvent : public Event
	{
	public:
		MouseScrolledEvent(float _mouseXOffset, float _mouseYOffset)
			:mouseXOffset(_mouseXOffset), mouseYOffset(_mouseYOffset) {}
		inline Float32 GetXOffset() const { return mouseXOffset; }
		inline Float32 GetYOffset() const { return mouseYOffset; }
		String ToString() const override
		{
			return "MouseScrollEvent: " + Daydream::ToString(GetXOffset()) + ", " + Daydream::ToString(GetYOffset());
		}
		EVENT_CLASS_TYPE(MouseScrolled)
		EVENT_CLASS_CATEGORY(EventCategoryMouse | EventCategoryInput)
	private:
		Float32 mouseXOffset, mouseYOffset;
	};
	class MouseButtonEvent : public Event
	{
	public:
		inline Int32 GetMouseButton() const { return mouseButton; }
		EVENT_CLASS_CATEGORY(EventCategoryMouse | EventCategoryInput)
	protected:
		MouseButtonEvent(int _mouseButton)
			:mouseButton(_mouseButton) {}
		int mouseButton;
	};
	class MouseButtonPressedEvent : public MouseButtonEvent
	{
	public:
		MouseButtonPressedEvent(int _mouseButton)
			: MouseButtonEvent(_mouseButton) {}
		String ToString() const override
		{
			return "MouseButtonPressedEvent: " + Daydream::ToString(mouseButton);
		}
		EVENT_CLASS_TYPE(MouseButtonPressed)
	};
	class MouseButtonReleasedEvent : public MouseButtonEvent
	{
	public:
		MouseButtonReleasedEvent(int _mouseButton)
			: MouseButtonEvent(_mouseButton) {}
		String ToString() const override
		{
			return "MouseButtonReleasedEvent: " + Daydream::ToString(mouseButton);
		}
		EVENT_CLASS_TYPE(MouseButtonReleased)
	};
}