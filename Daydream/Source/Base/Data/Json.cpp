#include "DaydreamPCH.h"
#include "Json.h"

#include <charconv>
#include <cmath>

#include "ParseNumber.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 MaxDepth = 256;

		class JsonParser
		{
		public:
			JsonParser(StringView _text, String& _outError, bool _isLine) : text(_text), error(_outError), isLine(_isLine) {}

			bool ParseDocument(DataValue& _outValue)
			{
				if (text.StartsWith("\xEF\xBB\xBF")) position = 3; // UTF-8 BOM

				if (!ParseValue(_outValue, 0)) return false;
				SkipSpace();
				return position == text.Size() || Fail("unexpected text after the end");
			}

		private:
			bool Fail(StringView _message)
			{
				error = _message;
				if (!isLine) error += " (line " + ToString(1 + DreamTL::Count(text.begin(), text.begin() + position, '\n')) + ")";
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

			bool ParseValue(DataValue& _outValue, UInt32 _depth)
			{
				if (_depth > MaxDepth) return Fail("nested too deeply");

				SkipSpace();
				switch (Peek())
				{
				case '{': return ParseObject(_outValue, _depth);
				case '[': return ParseList(_outValue, _depth);
				case '"':
				{
					String string;
					if (!ParseString(string)) return false;
					_outValue = Move(string);
					return true;
				}
				case 't':
					_outValue = true;
					return ConsumeWord("true") || Fail("unknown word");
				case 'f':
					_outValue = false;
					return ConsumeWord("false") || Fail("unknown word");
				case 'n':
					return ConsumeWord("null") || Fail("unknown word");
				default:
					return ParseNumberValue(_outValue);
				}
			}

			bool ParseObject(DataValue& _outValue, UInt32 _depth)
			{
				_outValue = DataValue::MakeObject();
				position++;
				if (Consume('}')) return true;

				do
				{
					SkipSpace();
					if (Peek() != '"') return Fail("expected a key");
					String key;
					DataValue value;
					if (!ParseString(key)) return false;
					if (!Consume(':')) return Fail("expected ':'");
					if (!ParseValue(value, _depth + 1)) return false;
					if (!_outValue.TryAdd(key, Move(value))) return Fail("the key \"" + key + "\" is used twice");
				} while (Consume(','));

				return Consume('}') || Fail("expected ',' or '}'");
			}

			bool ParseList(DataValue& _outValue, UInt32 _depth)
			{
				_outValue = DataValue::MakeList();
				position++;
				if (Consume(']')) return true;

				do
				{
					DataValue value;
					if (!ParseValue(value, _depth + 1)) return false;
					_outValue.Add(Move(value));
				} while (Consume(','));

				return Consume(']') || Fail("expected ',' or ']'");
			}

			bool SkipDigits()
			{
				const UInt32 start = position;
				while (Peek() >= '0' && Peek() <= '9') position++;
				return position > start;
			}

			bool ParseNumberValue(DataValue& _outValue)
			{
				const UInt32 start = position;
				if (Peek() == '-') position++;
				const bool startsWithZero = Peek() == '0';
				const UInt32 firstDigit = position;
				if (!SkipDigits())
				{
					position = start;
					return Fail("expected a value");
				}
				if (startsWithZero && position > firstDigit + 1) return Fail("bad number");
				if (Peek() == '.')
				{
					position++;
					if (!SkipDigits()) return Fail("bad number");
				}
				if (Peek() == 'e' || Peek() == 'E')
				{
					position++;
					if (Peek() == '+' || Peek() == '-') position++;
					if (!SkipDigits()) return Fail("bad number");
				}

				Float64 number = 0.0;
				if (!ParseNumber(text.Substring(start, position - start), number)) return Fail("bad number");
				_outValue = number;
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
						if (position > text.Size()) position = text.Size();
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
			bool isLine;
			UInt32 position = 0;
		};

		class JsonWriter
		{
		public:
			JsonWriter(String& _outText, String& _outError, bool _isLine) : text(_outText), error(_outError), isLine(_isLine) {}

			// On failure error is where the value is. The callers put their own key or index in front.
			bool Write(const DataValue& _value, UInt32 _depth)
			{
				if (_depth > MaxDepth) return Fail(" is nested too deeply");

				switch (_value.GetType())
				{
				case DataValue::Type::Null:   text += "null"; break;
				case DataValue::Type::Bool:   text += _value.AsBool() ? "true" : "false"; break;
				case DataValue::Type::Number: return WriteNumber(_value.AsNumber());
				case DataValue::Type::String: WriteString(_value.AsString()); break;
				case DataValue::Type::List:   return WriteList(_value, _depth);
				case DataValue::Type::Object: return WriteObject(_value, _depth);
				}
				return true;
			}

		private:
			bool Fail(StringView _message)
			{
				error = _message;
				return false;
			}

			void StartLine(UInt32 _depth)
			{
				if (isLine) return;
				text += '\n';
				for (UInt32 i = 0; i < _depth; i++) text += '\t';
			}

			bool WriteNumber(Float64 _number)
			{
				if (!std::isfinite(_number)) return Fail(" is not a finite number");

				// The shortest text of 1000000.0 is 1e+06, which is harder to read
				constexpr Float64 MaxWhole = 9007199254740992.0; // 2^53
				const bool isWhole = _number == std::floor(_number) && std::abs(_number) <= MaxWhole;
				const bool isMinusZero = _number == 0.0 && std::signbit(_number);
				text += isWhole && !isMinusZero ? ToString(static_cast<Int64>(_number)) : ToString(_number);
				return true;
			}

			void WriteString(StringView _string)
			{
				text += '"';
				for (const char current : _string)
				{
					switch (current)
					{
					case '"':  text += "\\\""; break;
					case '\\': text += "\\\\"; break;
					case '\n': text += "\\n"; break;
					case '\r': text += "\\r"; break;
					case '\t': text += "\\t"; break;
					default:
						if (static_cast<UInt8>(current) >= 0x20)
						{
							text += current;
							break;
						}
						text += "\\u00";
						text += "0123456789abcdef"[current >> 4];
						text += "0123456789abcdef"[current & 0xF];
					}
				}
				text += '"';
			}

			// In one line, like a position, unless there are lists or objects in it.
			bool WriteList(const DataValue& _list, UInt32 _depth)
			{
				bool isOneLine = true;
				for (UInt32 i = 0; i < _list.GetSize() && !isLine; i++)
				{
					const DataValue::Type type = _list.At(i).GetType();
					if (type == DataValue::Type::List || type == DataValue::Type::Object) isOneLine = false;
				}

				text += '[';
				for (UInt32 i = 0; i < _list.GetSize(); i++)
				{
					if (i > 0) text += isOneLine && !isLine ? ", " : ",";
					if (!isOneLine) StartLine(_depth + 1);
					if (!Write(_list.At(i), _depth + 1))
					{
						error = "[" + ToString(i) + "]" + error;
						return false;
					}
				}
				if (!isOneLine) StartLine(_depth);
				text += ']';
				return true;
			}

			bool WriteObject(const DataValue& _object, UInt32 _depth)
			{
				text += '{';
				for (UInt32 i = 0; i < _object.GetSize(); i++)
				{
					if (i > 0) text += ',';
					StartLine(_depth + 1);
					WriteString(_object.GetKey(i));
					text += isLine ? ":" : ": ";
					if (!Write(_object.At(i), _depth + 1))
					{
						error = "." + _object.GetKey(i) + error;
						return false;
					}
				}
				if (_object.GetSize() > 0) StartLine(_depth);
				text += '}';
				return true;
			}

			String& text;
			String& error;
			bool isLine;
		};

		bool Write(const DataValue& _value, bool _isLine, String& _outText, String& _outError)
		{
			_outText.Clear();
			if (JsonWriter(_outText, _outError, _isLine).Write(_value, 0)) return true;

			_outText.Clear();
			_outError = _outError.StartsWith(".") ? String(_outError.Substring(1)) : "the value" + _outError;
			return false;
		}
	}

	bool ReadJson(StringView _text, DataValue& _outValue, String& _outError)
	{
		_outValue = DataValue();
		return JsonParser(_text, _outError, false).ParseDocument(_outValue);
	}

	bool ReadJsonLine(StringView _line, DataValue& _outValue, String& _outError)
	{
		_outValue = DataValue();
		return JsonParser(_line, _outError, true).ParseDocument(_outValue);
	}

	bool WriteJson(const DataValue& _value, String& _outText, String& _outError)
	{
		if (!Write(_value, false, _outText, _outError)) return false;
		_outText += '\n';
		return true;
	}

	bool WriteJsonLine(const DataValue& _value, String& _outText, String& _outError)
	{
		return Write(_value, true, _outText, _outError);
	}
}
