#include "DaydreamPCH.h"

#if defined(__linux__) || defined(__APPLE__)

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "Base/IO/LocalConnection.h"
#include "Base/IO/LocalServer.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 BufferSize = 64 * 1024;

		bool IsPrivateFolder(const String& _path)
		{
			struct stat info;
			return lstat(_path.CStr(), &info) == 0 && S_ISDIR(info.st_mode) && info.st_uid == geteuid() && (info.st_mode & 077) == 0;
		}

		// 소켓 파일의 자리. 다른 사용자가 들어올 수 없는 폴더에만 만든다
		bool GetSocketAddress(StringView _name, sockaddr_un& _outAddress, String& _outError)
		{
			const char* runtimeFolder = std::getenv("XDG_RUNTIME_DIR");
			String folder = runtimeFolder != nullptr ? runtimeFolder : "";
			if (folder.IsEmpty() || !IsPrivateFolder(folder))
			{
				folder = "/tmp/Daydream-" + ToString(static_cast<UInt32>(geteuid()));
				mkdir(folder.CStr(), 0700);
				if (!IsPrivateFolder(folder))
				{
					_outError = "the folder " + folder + " must belong only to you";
					return false;
				}
			}

			const String path = folder + "/" + String(_name) + ".sock";
			_outAddress = {};
			_outAddress.sun_family = AF_UNIX;
			if (path.Size() >= sizeof(_outAddress.sun_path))
			{
				_outError = "the path " + path + " is too long for a socket";
				return false;
			}
			std::memcpy(_outAddress.sun_path, path.CStr(), path.Size());
			return true;
		}

		String GetSystemError(StringView _message)
		{
			return String(_message) + " (" + std::strerror(errno) + ")";
		}

		void SetUp(int _socket)
		{
			fcntl(_socket, F_SETFL, fcntl(_socket, F_GETFL) | O_NONBLOCK);
			fcntl(_socket, F_SETFD, FD_CLOEXEC);
#if defined(__APPLE__)
			// 끊긴 곳에 보내면 신호가 와서 프로그램이 죽는다. Linux는 send에서 막는다
			const int isOn = 1;
			setsockopt(_socket, SOL_SOCKET, SO_NOSIGPIPE, &isOn, sizeof(isOn));
#endif
		}

		int OpenSocket()
		{
			const int result = socket(AF_UNIX, SOCK_STREAM, 0);
			if (result >= 0) SetUp(result);
			return result;
		}

		bool ConnectSocket(int _socket, const sockaddr_un& _address)
		{
			return connect(_socket, reinterpret_cast<const sockaddr*>(&_address), sizeof(_address)) == 0;
		}

		bool BindSocket(int _socket, const sockaddr_un& _address)
		{
			return bind(_socket, reinterpret_cast<const sockaddr*>(&_address), sizeof(_address)) == 0;
		}

		// 죽은 프로그램이 남긴 소켓 파일이면 지운다. 받는 프로그램이 있으면 false
		bool RemoveDeadSocket(const sockaddr_un& _address)
		{
			struct stat info;
			if (lstat(_address.sun_path, &info) != 0) return errno == ENOENT;
			if (!S_ISSOCK(info.st_mode)) return false;

			const int probe = OpenSocket();
			if (probe < 0) return false;
			const bool isDead = !ConnectSocket(probe, _address) && errno == ECONNREFUSED;
			close(probe);
			return isDead && unlink(_address.sun_path) == 0;
		}
	}

	struct LocalConnection::Channel
	{
		int socket;
		String::SizeType sentSize = 0;   // unsent에서 여기까지 보냈다

		explicit Channel(int _socket) : socket(_socket) {}
		~Channel() { close(socket); }
	};

	LocalConnection::LocalConnection() = default;
	LocalConnection::~LocalConnection() = default;

	bool LocalConnection::Connect(StringView _name, String& _outError)
	{
		Reset();
		sockaddr_un address = {};
		if (!CheckName(_name, _outError) || !GetSocketAddress(_name, address, _outError)) return false;

		const int opened = OpenSocket();
		if (opened < 0)
		{
			_outError = GetSystemError("cannot make a socket");
			return false;
		}
		bool isConnected = ConnectSocket(opened, address);
		for (UInt32 i = 0; i < 200 && !isConnected && errno == EAGAIN; i++)   // 받는 쪽의 줄이 꽉 찼다
		{
			usleep(10 * 1000);
			isConnected = ConnectSocket(opened, address);
		}
		if (!isConnected)
		{
			if (errno == ENOENT || errno == ECONNREFUSED) _outError = "no program is listening as " + String(_name);
			else if (errno == EAGAIN) _outError = "the program listening as " + String(_name) + " is too busy";
			else _outError = GetSystemError("cannot connect to " + String(_name));
			close(opened);
			return false;
		}
		channel = MakeUnique<Channel>(opened);
		return true;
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
		if (channel == nullptr) return;

		pollfd target = {};
		target.fd = channel->socket;
		target.events = static_cast<short>(isSending ? POLLIN | POLLOUT : POLLIN);
		poll(&target, 1, static_cast<int>(_milliseconds));
	}

	bool LocalConnection::Receive()
	{
		char buffer[BufferSize];
		for (UInt32 total = 0; total < MaxReceiveSize;)
		{
			const ssize_t size = recv(channel->socket, buffer, sizeof(buffer), 0);
			if (size == 0) return false;
			if (size < 0)
			{
				if (errno == EINTR) continue;
				return errno == EAGAIN || errno == EWOULDBLOCK;
			}
			received.Append(StringView(buffer, static_cast<StringView::SizeType>(size)));
			total += static_cast<UInt32>(size);
		}
		return true;
	}

	void LocalConnection::Send()
	{
#if defined(__APPLE__)
		constexpr int Flags = 0;
#else
		constexpr int Flags = MSG_NOSIGNAL;
#endif
		while (channel->sentSize < unsent.Size())
		{
			const ssize_t size = send(channel->socket, unsent.CStr() + channel->sentSize, unsent.Size() - channel->sentSize, Flags);
			if (size >= 0)
			{
				channel->sentSize += static_cast<String::SizeType>(size);
				continue;
			}
			if (errno == EINTR) continue;
			isSending = errno == EAGAIN || errno == EWOULDBLOCK;
			if (isSending) return;
			break;   // 끊겨서 보내지 못한 것은 버린다. 끊긴 것은 Receive가 알린다. 상대가 끊기 전에 보낸 것은 아직 읽을 수 있다
		}
		unsent.Clear();
		channel->sentSize = 0;
		isSending = false;
	}

	struct LocalServer::Listener
	{
		int socket = -1;
		sockaddr_un address = {};

		~Listener()
		{
			unlink(address.sun_path);
			close(socket);
		}
	};

	LocalServer::LocalServer() = default;
	LocalServer::~LocalServer() = default;

	bool LocalServer::Open(StringView _name, String& _outError)
	{
		Close();
		sockaddr_un address = {};
		if (!LocalConnection::CheckName(_name, _outError) || !GetSocketAddress(_name, address, _outError)) return false;

		const int opened = OpenSocket();
		if (opened < 0)
		{
			_outError = GetSystemError("cannot make a socket");
			return false;
		}
		if (!RemoveDeadSocket(address))
		{
			_outError = "another program is listening as " + String(_name) + " already";
			close(opened);
			return false;
		}
		if (!BindSocket(opened, address) || chmod(address.sun_path, 0600) != 0 || listen(opened, 8) != 0)
		{
			_outError = GetSystemError("cannot listen as " + String(_name));
			close(opened);
			return false;
		}
		listener = MakeUnique<Listener>();
		listener->socket = opened;
		listener->address = address;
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

		const int accepted = accept(listener->socket, nullptr, nullptr);
		if (accepted < 0) return false;
		SetUp(accepted);
		_outConnection.Reset();
		_outConnection.channel = MakeUnique<LocalConnection::Channel>(accepted);
		return true;
	}
}

#endif
