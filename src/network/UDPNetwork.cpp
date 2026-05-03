#include "network/UDPNetwork.hpp"
#include "network/SessionManager.hpp"
#include "common/Logger.hpp"
#include <iostream>

UDPNetwork::~UDPNetwork()
{
    Shutdown();
}

UDPNetwork& UDPNetwork::Instance()
{
    static UDPNetwork instance;
    return instance;
}

bool UDPNetwork::Initialize(const std::string& host, uint16_t port)
{
    if (m_initialized)
    {
        LOG_WARN("UDPNetwork already initialized");
        return true;
    }

    m_port = port;
    m_recvBuffer.resize(MAX_PACKET_SIZE * 4);

#ifdef _WIN32
    if (WSAStartup(MAKEWORD(2, 2), &m_wsaData) != 0)
    {
        LOG_ERROR("WSAStartup failed");
        return false;
    }
#endif

    m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (m_socket < 0)
    {
        LOG_ERROR("Failed to create socket");
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

#ifdef _WIN32
    u_long nonBlock = 1;
    if (ioctlsocket(m_socket, FIONBIO, &nonBlock) != 0)
    {
        LOG_ERROR("Failed to set non-blocking mode");
        closesocket(m_socket);
        WSACleanup();
        return false;
    }
#else
    int flags = fcntl(m_socket, F_GETFL, 0);
    if (flags < 0 || fcntl(m_socket, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        LOG_ERROR("Failed to set non-blocking mode");
        close(m_socket);
        return false;
    }
#endif

    int broadcastEnable = 1;
    setsockopt(m_socket, SOL_SOCKET, SO_BROADCAST, 
               (const char*)&broadcastEnable, sizeof(broadcastEnable));

    int bufferSize = 1024 * 1024;
    setsockopt(m_socket, SOL_SOCKET, SO_RCVBUF, 
               (const char*)&bufferSize, sizeof(bufferSize));
    setsockopt(m_socket, SOL_SOCKET, SO_SNDBUF, 
               (const char*)&bufferSize, sizeof(bufferSize));

    memset(&m_serverAddress, 0, sizeof(m_serverAddress));
    m_serverAddress.sin_family = AF_INET;
    m_serverAddress.sin_port = htons(port);
    
    if (host.empty() || host == "0.0.0.0")
    {
        m_serverAddress.sin_addr.s_addr = INADDR_ANY;
    }
    else
    {
#ifdef _WIN32
        m_serverAddress.sin_addr.s_addr = inet_addr(host.c_str());
#else
        inet_pton(AF_INET, host.c_str(), &m_serverAddress.sin_addr);
#endif
    }

    if (bind(m_socket, (struct sockaddr*)&m_serverAddress, sizeof(m_serverAddress)) < 0)
    {
        LOG_ERROR("Failed to bind socket on port ", port);
#ifdef _WIN32
        closesocket(m_socket);
        WSACleanup();
#else
        close(m_socket);
#endif
        return false;
    }

    m_initialized = true;
    LOG_INFO("UDPNetwork initialized on port ", port);
    return true;
}

void UDPNetwork::Shutdown()
{
    Stop();
    
    if (m_socket >= 0)
    {
#ifdef _WIN32
        closesocket(m_socket);
#else
        close(m_socket);
#endif
        m_socket = -1;
    }

#ifdef _WIN32
    if (m_initialized)
    {
        WSACleanup();
    }
#endif

    m_initialized = false;
    LOG_INFO("UDPNetwork shutdown");
}

void UDPNetwork::Start()
{
    if (m_running)
    {
        LOG_WARN("UDPNetwork already running");
        return;
    }

    m_running = true;
    m_receiveThread = std::make_unique<std::thread>(&UDPNetwork::ReceiveLoop, this);
    LOG_INFO("UDPNetwork started");
}

void UDPNetwork::Stop()
{
    if (!m_running)
        return;

    m_running = false;
    
    if (m_receiveThread && m_receiveThread->joinable())
    {
        m_receiveThread->join();
    }
    m_receiveThread.reset();
    
    LOG_INFO("UDPNetwork stopped");
}

void UDPNetwork::ReceiveLoop()
{
    LOG_INFO("Receive loop started");

    while (m_running)
    {
        sockaddr_in senderAddr;
        socklen_t senderLen = sizeof(senderAddr);
        
        int bytesRead = recvfrom(m_socket, (char*)m_recvBuffer.data(), 
                                   (int)m_recvBuffer.size(), 0, 
                                   (struct sockaddr*)&senderAddr, &senderLen);

        if (bytesRead > 0)
        {
            ProcessReceivedData(m_recvBuffer.data(), (size_t)bytesRead, senderAddr);
        }
        else if (bytesRead < 0)
        {
#ifdef _WIN32
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK && error != WSAEINTR)
            {
                LOG_ERROR("recvfrom error: ", error);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
#else
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
            {
                LOG_ERROR("recvfrom error: ", errno);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
#endif
        }

        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
}

void UDPNetwork::ProcessReceivedData(const uint8_t* data, size_t size, const sockaddr_in& sender)
{
    auto& sessionManager = SessionManager::Instance();
    auto session = sessionManager.GetSessionByAddress(sender);
    
    if (!session)
    {
        session = sessionManager.CreateSession(sender);
    }

    session->UpdateLastActive();

    size_t consumed = 0;
    auto packets = Packet::DeserializeStream(data, size, consumed);
    
    for (auto& packet : packets)
    {
        HandlePacket(session, packet);
    }
}

void UDPNetwork::HandlePacket(std::shared_ptr<Session> session, Packet& packet)
{
    PacketType type = packet.GetType();
    uint64_t clientSeq = packet.GetClientSequence();
    
    if (type == PacketType::Heartbeat)
    {
        session->UpdateHeartbeat();
        Packet response(PacketType::Heartbeat);
        response.SetServerSequence(session->GetNextServerSequence());
        SendTo(session, response);
        return;
    }

    if (!session->ValidateClientSequence(clientSeq))
    {
        LOG_DEBUG("Discarding outdated packet type: ", static_cast<int>(type), 
                  " seq: ", clientSeq);
        return;
    }
    
    session->UpdateLastClientSequence(clientSeq);

    std::lock_guard<std::mutex> lock(m_handlerMutex);
    auto it = m_handlers.find(type);
    if (it != m_handlers.end())
    {
        try
        {
            it->second(session, packet);
        }
        catch (const std::exception& e)
        {
            LOG_ERROR("Exception in packet handler: ", e.what());
        }
        catch (...)
        {
            LOG_ERROR("Unknown exception in packet handler");
        }
    }
    else
    {
        LOG_WARN("No handler registered for packet type: ", static_cast<int>(type));
    }
}

void UDPNetwork::SendTo(const sockaddr_in& address, const std::vector<uint8_t>& data)
{
    if (data.empty())
        return;

    int sent = sendto(m_socket, (const char*)data.data(), (int)data.size(), 0,
                      (struct sockaddr*)&address, sizeof(address));
    
    if (sent < 0)
    {
        LOG_WARN("sendto failed");
    }
}

void UDPNetwork::SendTo(const sockaddr_in& address, const Packet& packet)
{
    auto serialized = packet.Serialize();
    SendTo(address, serialized);
}

void UDPNetwork::SendTo(std::shared_ptr<Session> session, const Packet& packet)
{
    if (session)
    {
        Packet packetWithSeq = packet;
        packetWithSeq.SetServerSequence(session->GetNextServerSequence());
        SendTo(session->GetAddress(), packetWithSeq);
    }
}

void UDPNetwork::Broadcast(const std::vector<uint8_t>& data)
{
    auto& sessionManager = SessionManager::Instance();
    sessionManager.ForEachSession([&](std::shared_ptr<Session> session)
    {
        SendTo(session->GetAddress(), data);
    });
}

void UDPNetwork::Broadcast(const Packet& packet)
{
    auto serialized = packet.Serialize();
    Broadcast(serialized);
}

void UDPNetwork::RegisterHandler(PacketType type, PacketHandler handler)
{
    std::lock_guard<std::mutex> lock(m_handlerMutex);
    m_handlers[type] = handler;
}

void UDPNetwork::UnregisterHandler(PacketType type)
{
    std::lock_guard<std::mutex> lock(m_handlerMutex);
    m_handlers.erase(type);
}
