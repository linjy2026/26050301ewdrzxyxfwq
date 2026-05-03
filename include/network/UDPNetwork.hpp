#pragma once

#include "network/Packet.hpp"
#include "network/Session.hpp"
#include "core/NonCopyable.hpp"
#include "common/Types.hpp"
#include <vector>
#include <cstdint>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <unordered_map>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#endif

using PacketHandler = std::function<void(std::shared_ptr<Session>, Packet&)>;

class UDPNetwork : private NonCopyable
{
public:
    static UDPNetwork& Instance();

    bool Initialize(const std::string& host, uint16_t port);
    void Shutdown();

    void Start();
    void Stop();

    void SendTo(const sockaddr_in& address, const std::vector<uint8_t>& data);
    void SendTo(const sockaddr_in& address, const Packet& packet);
    void SendTo(std::shared_ptr<Session> session, const Packet& packet);

    void Broadcast(const std::vector<uint8_t>& data);
    void Broadcast(const Packet& packet);

    void RegisterHandler(PacketType type, PacketHandler handler);
    void UnregisterHandler(PacketType type);

    bool IsRunning() const { return m_running; }
    int GetSocket() const { return m_socket; }
    uint16_t GetPort() const { return m_port; }

private:
    UDPNetwork() = default;
    ~UDPNetwork();

    void ReceiveLoop();
    void ProcessReceivedData(const uint8_t* data, size_t size, const sockaddr_in& sender);
    void HandlePacket(std::shared_ptr<Session> session, Packet& packet);

    bool m_initialized = false;
    std::atomic<bool> m_running{false};
    
    int m_socket = -1;
    uint16_t m_port = 0;
    sockaddr_in m_serverAddress;
    
    std::unique_ptr<std::thread> m_receiveThread;
    std::unordered_map<PacketType, PacketHandler> m_handlers;
    std::mutex m_handlerMutex;
    std::vector<uint8_t> m_recvBuffer;

#ifdef _WIN32
    WSADATA m_wsaData;
#endif
};
