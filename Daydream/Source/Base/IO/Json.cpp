#include "DaydreamPCH.h"
#include "Json.h"

#include <charconv>

namespace Daydream
{
	class JsonParser
	{
	public:
		JsonParser(StringView _text, String& _outError) : text(_text), error(_outError) {}

		bool ParseDocument(JsonValue& _outValue)
		{
			if (text.StartsWith("\xEF\xBB\xBF")) position = 3; // UTF-8 BOM

			if (!ParseValue(_outValue, 0)) return false;
			SkipSpace();
			return position == text.Size() || Fail("unexpected text after the end");
		}

	private:
		static constexpr UInt32 maxDepth = 256;

		bool Fail(const char* _message)
		{
			const UInt64 line = 1 + DreamSTL::Count(text.begin(), text.begin() + position, '\n');
			error = String(_message) + " (line " + ToString(line) + ")";
			return false;
		}

		char Peek() const { return position < text.Size() ? text[position] : '\0'; }

		void SkipSpace()
		{
			while (Peek() == ' ' || Peek() == '\t' || Peek() == '\n' || Peek() == '\r') position++;
		}

		bool Consume(char _char)
		{
			SkipSpace();
			if (Peek() != _char) return false;
			position++;
			return true;
		}

		bool ConsumeWord(StringView _word)
		{
			if (!text.Substring(position).StartsWith(_word)) return false;
			position += _word.Size();
			return true;
		}

		bool ParseValue(JsonValue& _outValue, UInt32 _depth)
		{
			if (_depth > maxDepth) return Fail("nested too deeply");

			SkipSpace();
			switch (Peek())
			{
			case '{': return ParseObject(_outValue, _depth);
			case '[': return ParseArray(_outValue, _depth);
			case '"':
				_outValue.type = JsonValue::Type::String;
				return ParseString(_outValue.string);
			case 't':
			case 'f':
				_outValue.type = JsonValue::Type::Bool;
				_outValue.number = Peek() == 't' ? 1.0 : 0.0;
				return ConsumeWord("true") || ConsumeWord("false") || Fail("unknown word");
			case 'n':
				return ConsumeWord("null") || Fail("unknown word");
			default:
				return ParseNumber(_outValue);
			}
		}

		bool ParseObject(JsonValue& _outValue, UInt32 _depth)
		{
			_outValue.type = JsonValue::Type::Object;
			position++;
			if (Consume('}')) return true;

			do
			{
				SkipSpace();
				if (Peek() != '"') return Fail("expected a key");
				if (!ParseString(_outValue.keys.Emplace())) return false;
				if (!Consume(':')) return Fail("expected ':'");
				if (!ParseValue(_outValue.items.Emplace(), _depth + 1)) return false;
			} while (Consume(','));

			return Consume('}') || Fail("expected ',' or '}'");
		}

		bool ParseArray(JsonValue& _outValue, UInt32 _depth)
		{
			_outValue.type = JsonValue::Type::Array;
			position++;
			if (Consume(']')) return true;

			do
			{
				if (!ParseValue(_outValue.items.Emplace(), _depth + 1)) return false;
			} while (Consume(','));

			return Consume(']') || Fail("expected ',' or ']'");
		}

		bool ParseNumber(JsonValue& _outValue)
		{
			// from_chars also takes "inf" and "nan", which JSON doesn't have.
			const char first = Peek() == '-' && position + 1 < text.Size() ? text[position + 1] : Peek();
			if (first < '0' || first > '9') return Fail("expected a value");

			const char* begin = text.Data() + position;
			const auto [end, errorCode] = std::from_chars(begin, text.Data() + text.Size(), _outValue.number);
			if (errorCode != std::errc()) return Fail("bad number");

			_outValue.type = JsonValue::Type::Number;
			position += static_cast<UInt32>(end - begin);
			return true;
		}

		bool ParseString(String& _outString)
		{
			position++;
			while (position < text.Size())
			{
				const char current = text[position++];
				if (current == '"') return true;
				if (current != '\\')
				{
					_outString += current;
					continue;
				}

				const char escaped = Peek();
				position++;
				switch (escaped)
				{
				case '"':
				case '\\':
				case '/': _outString += escaped; break;
				case 'b': _outString += '\b'; break;
				case 'f': _outString += '\f'; break;
				case 'n': _outString += '\n'; break;
				case 'r': _outString += '\r'; break;
				case 't': _outString += '\t'; break;
				case 'u':
					if (!ParseUnicode(_outString)) return Fail("bad \\u escape");
					break;
				default:
					position = Math::Min(position, text.Size());
					return Fail("bad escape");
				}
			}
			return Fail("string has no end");
		}

		bool ParseHex4(UInt32& _outCode)
		{
			if (position + 4 > text.Size()) return false;
			const char* begin = text.Data() + position;
			const auto [end, errorCode] = std::from_chars(begin, begin + 4, _outCode, 16);
			position += 4;
			return errorCode == std::errc() && end == begin + 4;
		}

		// Appends the character as UTF-8. Characters past U+FFFF are written as two escapes.
		bool ParseUnicode(String& _outString)
		{
			UInt32 code = 0;
			if (!ParseHex4(code)) return false;

			if (code >= 0xD800 && code < 0xDC00)
			{
				UInt32 low = 0;
				if (!ConsumeWord("\\u") || !ParseHex4(low) || low < 0xDC00 || low > 0xDFFF) return false;
				code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
			}
			else if (code >= 0xDC00 && code <= 0xDFFF) return false;

			if (code < 0x80)
			{
				_outString += static_cast<char>(code);
				return true;
			}

			const UInt32 extraBytes = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
			const UInt32 firstByteMark[] = { 0, 0xC0, 0xE0, 0xF0 };
			_outString += static_cast<char>(firstByteMark[extraBytes] | (code >> (6 * extraBytes)));
			for (UInt32 i = extraBytes; i-- > 0;)
			{
				_outString += static_cast<char>(0x80 | ((code >> (6 * i)) & 0x3F));
			}
			return true;
		}

		StringView text;
		String& error;
		UInt32 position = 0;
	};

	namespace
	{
		const JsonValue nullValue;
	}

	bool JsonValue::Parse(StringView _text, JsonValue& _outValue, String& _outError)
	{
		_outValue = JsonValue();
		return JsonParser(_text, _outError).ParseDocument(_outValue);
	}

	const JsonValue& JsonValue::At(UInt64 _index) const
	{
		return _index < items.Size() ? items[_index] : nullValue;
	}

	const JsonValue& JsonValue::Find(StringView _key) const
	{
		for (UInt32 i = 0; i < keys.Size(); i++)
		{
			if (keys[i] == _key) return items[i];
		}
		return nullValue;
	}

	UInt32 JsonValue::AsUInt(UInt32 _default) const
	{
		if (type != Type::Number || number < 0.0 || number > UINT32_MAX || number != std::floor(number)) return _default;
		return static_cast<UInt32>(number);
	}
}
