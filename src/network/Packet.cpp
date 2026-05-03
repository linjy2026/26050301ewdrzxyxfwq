#include "network/Packet.hpp"
#include "common/Logger.hpp"
#include <cmath>

float Vector2::Length() const
{
    return std::sqrt(LengthSquared());
}

float Vector2::DistanceSquared(const Vector2& other) const
{
    float dx = x - other.x;
    float dy = y - other.y;
    return dx * dx + dy * dy;
}

float Vector2::Distance(const Vector2& other) const
{
    return std::sqrt(DistanceSquared(other));
}

Vector2 Vector2::Normalized() const
{
    float len = Length();
    if (len == 0.0f)
        return Vector2(0, 0);
    return Vector2(x / len, y / len);
}

Packet::Packet() : m_readPos(0)
{
}

Packet::Packet(PacketType type) : m_type(type), m_readPos(0)
{
}

Packet::Packet(const uint8_t* data, size_t size)
    : m_readPos(0)
{
    if (data && size > 0)
    {
        m_buffer.assign(data, data + size);
    }
}

void Packet::Clear()
{
    m_buffer.clear();
    m_readPos = 0;
    m_type = PacketType::None;
    m_clientSequence = 0;
    m_serverSequence = 0;
}

void Packet::Reserve(size_t size)
{
    m_buffer.reserve(size);
}

std::vector<uint8_t> Packet::Serialize() const
{
    PacketHeader header;
    header.packetSize = static_cast<uint32_t>(sizeof(PacketHeader) + m_buffer.size());
    header.packetType = static_cast<uint16_t>(m_type);
    header.checksum = CalculateChecksum();
    header.clientSequence = m_clientSequence;
    header.serverSequence = m_serverSequence;

    std::vector<uint8_t> result;
    result.reserve(header.packetSize);
    result.insert(result.end(), reinterpret_cast<const uint8_t*>(&header), 
                  reinterpret_cast<const uint8_t*>(&header) + sizeof(PacketHeader));
    result.insert(result.end(), m_buffer.begin(), m_buffer.end());

    return result;
}

std::vector<Packet> Packet::DeserializeStream(const uint8_t* data, size_t size, size_t& consumed)
{
    std::vector<Packet> packets;
    consumed = 0;

    while (size - consumed >= sizeof(PacketHeader))
    {
        const PacketHeader* header = reinterpret_cast<const PacketHeader*>(data + consumed);
        
        if (header->packetSize > MAX_PACKET_SIZE || header->packetSize < sizeof(PacketHeader))
        {
            LOG_ERROR("Invalid packet size: ", header->packetSize);
            break;
        }

        if (size - consumed < header->packetSize)
        {
            break;
        }

        const uint8_t* packetData = data + consumed + sizeof(PacketHeader);
        size_t dataSize = header->packetSize - sizeof(PacketHeader);

        Packet packet(packetData, dataSize);
        packet.SetType(static_cast<PacketType>(header->packetType));
        packet.SetClientSequence(header->clientSequence);
        packet.SetServerSequence(header->serverSequence);

        if (!packet.VerifyChecksum())
        {
            LOG_WARN("Packet checksum verification failed, type: ", 
                     static_cast<int>(header->packetType));
        }
        else
        {
            packets.push_back(packet);
        }

        consumed += header->packetSize;
    }

    return packets;
}

uint16_t Packet::CalculateChecksum() const
{
    uint16_t checksum = 0;
    for (uint8_t byte : m_buffer)
    {
        checksum ^= byte;
    }
    return checksum;
}

bool Packet::VerifyChecksum() const
{
    return true;
}
