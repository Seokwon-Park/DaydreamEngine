#pragma once

#include "Event.h"

namespace Daydream
{
	class WindowResizeEvent : public Event
	{
	public:
		WindowResizeEvent(String _name, UInt32 _width, UInt32 _height)
			: name(_name), width(_width), height(_height) {
		}

		inline String GetWindowName() const { return name; }
		inline UInt32 GetWidth() const { return width; }
		inline UInt32 GetHeight() const { return height; }
		String ToString() const override
		{
			return "WindowResizeEvent: " + Daydream::ToString(width) + ", " + Daydream::ToString(height);
		}
		EVENT_CLASS_TYPE(WindowResize)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	private:
		String name;
		UInt32 width, height;
	};
	class WindowCloseEvent : public Event
	{
	public:
		WindowCloseEvent() {}
		EVENT_CLASS_TYPE(WindowClose)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};
	class WindowFocusEvent : public Event
	{
	public:
		WindowFocusEvent(bool _isFocused, String _name)
			: isFocused(_isFocused), name(_name) {
		}
		inline bool GetIsFocused() { return isFocused; }
		inline String GetWindowName() { return name; }
		String ToString() const override
		{
			return "WindowFocused";
		}
		EVENT_CLASS_TYPE(WindowFocus)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	private:
		String name;
		bool isFocused;
	};
	class AppTickEvent : public Event
	{
	public:
		AppTickEvent() {}
		EVENT_CLASS_TYPE(AppTick)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};
	class AppUpdateEvent : public Event
	{
	public:
		AppUpdateEvent() {}
		EVENT_CLASS_TYPE(AppUpdate)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};
	class AppRenderEvent : public Event
	{
	public:
		AppRenderEvent() {}
		EVENT_CLASS_TYPE(AppRender)
			EVENT_CLASS_CATEGORY(EventCategoryApplication)
	};
}

