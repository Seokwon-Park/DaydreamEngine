#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>
#include <sddl.h>

#include "Base/Container/Array.h"
#include "Base/IO/LocalConnection.h"
#include "Base/IO/LocalServer.h"

namespace Daydream
{
	namespace
	{
		constexpr DWORD BufferSize = 64 * 1024;

		// 시켜 두고 나중에 확인하는 일 하나. 끝날 때까지 주소가 바뀌면 안 된다
		struct Operation
		{
			OVERLAPPED overlapped = {};
			bool isPending = false;

			Operation() { overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); }
			~Operation() { CloseHandle(overlapped.hEvent); }
			Operation(const Operation&) = delete;
			Operation& operator=(const Operation&) = delete;

			// 새 일에 넘길 것
			OVERLAPPED* Prepare()
			{
				const HANDLE event = overlapped.hEvent;
				overlapped = {};
				overlapped.hEvent = event;
				return &overlapped;
			}

			enum class State { Pending, Done, Failed };
			State Check(HANDLE _pipe, DWORD& _outSize)
			{
				if (GetOverlappedResult(_pipe, &overlapped, &_outSize, FALSE))
				{
					isPending = false;
					return State::Done;
				}
				if (GetLastError() == ERROR_IO_INCOMPLETE) return State::Pending;
				isPending = false;
				return State::Failed;
			}

			// OS가 버퍼를 다 쓸 때까지 기다린다. 그 전에 버퍼를 지우면 안 된다
			void Cancel(HANDLE _pipe)
			{
				if (!isPending) return;
				CancelIoEx(_pipe, &overlapped);
				DWORD size = 0;
				GetOverlappedResult(_pipe, &overlapped, &size, TRUE);
				isPending = false;
			}
		};

		String GetPipePath(StringView _name)
		{
			return "\\\\.\\pipe\\" + String(_name);
		}

		// 이 프로그램을 실행한 사용자만 쓸 수 있다는 권한. 정하지 않으면 다른 사용자도 읽을 수 있다. 다 쓰면 LocalFree로 지운다
		PSECURITY_DESCRIPTOR CreateUserOnlyAccess()
		{
			HANDLE token = nullptr;
			if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return nullptr;

			DWORD size = 0;
			GetTokenInformation(token, TokenUser, nullptr, 0, &size);
			Array<UInt8> user;
			user.Resize(size);
			char* id = nullptr;
			const bool hasId = size > 0 && GetTokenInformation(token, TokenUser, user.Data(), size, &size)
				&& ConvertSidToStringSidA(reinterpret_cast<const TOKEN_USER*>(user.Data())->User.Sid, &id);
			CloseHandle(token);
			if (!hasId) return nullptr;

			const String access = "D:P(A;;GA;;;" + String(id) + ")";
			LocalFree(id);
			PSECURITY_DESCRIPTOR result = nullptr;
			ConvertStringSecurityDescriptorToSecurityDescriptorA(access.CStr(), SDDL_REVISION_1, &result, nullptr);
			return result;
		}
	}

	struct LocalConnection::Channel
	{
		HANDLE pipe;
		Operation read;
		Operation write;
		String writing;            // write가 끝날 때까지 둔다
		UInt8 buffer[BufferSize];

		explicit Channel(HANDLE _pipe) : pipe(_pipe) {}
		~Channel()
		{
			read.Cancel(pipe);
			write.Cancel(pipe);
			CloseHandle(pipe);
		}
	};

	LocalConnection::LocalConnection() = default;
	LocalConnection::~LocalConnection() = default;

	bool LocalConnection::Connect(StringView _name, String& _outError)
	{
		Reset();
		if (!CheckName(_name, _outError)) return false;

		const String path = GetPipePath(_name);
		const ULONGLONG endTime = GetTickCount64() + 2000;
		while (true)
		{
			// 이름을 가로챈 프로그램이 있어도 이 프로그램의 권한을 빌려 쓰지 못한다
			const HANDLE pipe = CreateFileA(path.CStr(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
				FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
			const DWORD error = GetLastError();
			if (pipe != INVALID_HANDLE_VALUE)
			{
				channel = MakeUnique<Channel>(pipe);
				return true;
			}

			const ULONGLONG now = GetTickCount64();
			if (error == ERROR_PIPE_BUSY && now < endTime)
			{
				WaitNamedPipeA(path.CStr(), static_cast<DWORD>(endTime - now));
				continue;
			}
			if (error == ERROR_FILE_NOT_FOUND) _outError = "no program is listening as " + String(_name);
			else if (error == ERROR_PIPE_BUSY) _outError = "the program listening as " + String(_name) + " is too busy";
			else if (error == ERROR_ACCESS_DENIED) _outError = "the program listening as " + String(_name) + " belongs to another user";
			else _outError = "cannot connect to " + String(_name) + " (Windows error " + ToString(static_cast<UInt32>(error)) + ")";
			return false;
		}
	}

	void LocalConnection::Close()
	{
		channel.Reset();
		unsent.Clear();
		isSending = false;
	}

	bool LocalConnection::IsOpen() const
	{
		return channel != nullptr;
	}

	void LocalConnection::Wait(UInt32 _milliseconds)
	{
		if (channel == nullptr || !channel->read.isPending) return;   // 읽기를 시켜 두지 않았으면 받을 것이 더 있을 수 있다

		const HANDLE events[] = { channel->read.overlapped.hEvent, channel->write.overlapped.hEvent };
		WaitForMultipleObjects(channel->write.isPending ? 2 : 1, events, FALSE, _milliseconds);
	}

	bool LocalConnection::Receive()
	{
		for (UInt32 total = 0; total < MaxReceiveSize;)
		{
			Operation& read = channel->read;
			if (!read.isPending)
			{
				if (!ReadFile(channel->pipe, channel->buffer, BufferSize, nullptr, read.Prepare()) && GetLastError() != ERROR_IO_PENDING) return false;
				read.isPending = true;
			}
			DWORD size = 0;
			const Operation::State state = read.Check(channel->pipe, size);
			if (state == Operation::State::Pending) return true;
			if (state == Operation::State::Failed) return false;
			received.Append(StringView(reinterpret_cast<const char*>(channel->buffer), size));
			total += size;
		}
		return true;
	}

	void LocalConnection::Send()
	{
		// 끊겨서 보내지 못한 것은 버린다. 끊긴 것은 Receive가 알린다. 상대가 끊기 전에 보낸 것은 아직 읽을 수 있다
		Operation& write = channel->write;
		while (true)
		{
			DWORD size = 0;
			isSending = write.isPending && write.Check(channel->pipe, size) == Operation::State::Pending;
			if (isSending || unsent.IsEmpty()) return;

			channel->writing = Move(unsent);
			unsent.Clear();
			const DWORD writingSize = static_cast<DWORD>(channel->writing.Size());
			write.isPending = WriteFile(channel->pipe, channel->writing.CStr(), writingSize, nullptr, write.Prepare()) || GetLastError() == ERROR_IO_PENDING;
		}
	}

	struct LocalServer::Listener
	{
		String path;
		PSECURITY_DESCRIPTOR access = nullptr;
		HANDLE pipe = INVALID_HANDLE_VALUE;   // 다음 연결을 기다리는 것. 연결되면 LocalConnection에 넘기고 새로 만든다
		Operation connect;

		~Listener()
		{
			if (pipe != INVALID_HANDLE_VALUE)
			{
				connect.Cancel(pipe);
				CloseHandle(pipe);
			}
			LocalFree(access);
		}

		bool CreatePipe(bool _isFirst)
		{
			SECURITY_ATTRIBUTES attributes = { sizeof(attributes), access, FALSE };
			// 처음 만들 때 같은 이름이 이미 있으면 실패한다. 다른 프로그램이 연 이름에 끼어들지 않는다
			pipe = CreateNamedPipeA(path.CStr(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (_isFirst ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
				PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES, BufferSize, BufferSize, 0, &attributes);
			if (pipe == INVALID_HANDLE_VALUE) return false;

			// 만들자마자 누가 연결했으면 기다릴 것 없이 실패한다. 그때는 isPending이 false다
			connect.isPending = !ConnectNamedPipe(pipe, connect.Prepare()) && GetLastError() == ERROR_IO_PENDING;
			return true;
		}
	};

	LocalServer::LocalServer() = default;
	LocalServer::~LocalServer() = default;

	bool LocalServer::Open(StringView _name, String& _outError)
	{
		Close();
		if (!LocalConnection::CheckName(_name, _outError)) return false;

		UniquePtr<Listener> opened = MakeUnique<Listener>();
		opened->path = GetPipePath(_name);
		opened->access = CreateUserOnlyAccess();
		if (opened->access == nullptr || !opened->CreatePipe(true))
		{
			const DWORD error = GetLastError();
			if (opened->access != nullptr && error == ERROR_ACCESS_DENIED) _outError = "another program is listening as " + String(_name) + " already";
			else _outError = "cannot listen as " + String(_name) + " (Windows error " + ToString(static_cast<UInt32>(error)) + ")";
			return false;
		}
		listener = Move(opened);
		return true;
	}

	void LocalServer::Close()
	{
		listener.Reset();
	}

	bool LocalServer::IsOpen() const
	{
		return listener != nullptr;
	}

	bool LocalServer::Accept(LocalConnection& _outConnection)
	{
		if (listener == nullptr) return false;
		if (listener->pipe == INVALID_HANDLE_VALUE && !listener->CreatePipe(false)) return false;   // 지난번에 만들지 못했다

		DWORD size = 0;
		const Operation::State state = listener->connect.isPending ? listener->connect.Check(listener->pipe, size) : Operation::State::Done;
		if (state == Operation::State::Pending) return false;

		const HANDLE pipe = listener->pipe;
		listener->CreatePipe(false);
		if (state == Operation::State::Failed)
		{
			CloseHandle(pipe);
			return false;
		}
		_outConnection.Reset();
		_outConnection.channel = MakeUnique<LocalConnection::Channel>(pipe);
		return true;
	}
}

#endif
