#pragma once

#include "common/Types.hpp"
#include <vector>
#include <cstdint>
#include <cstring>

#pragma pack(push, 1)
struct PacketHeader
{
    uint32_t packetSize;
    uint16_t packetType;
    uint16_t checksum;
    uint64_t clientSequence;
    uint64_t serverSequence;
};
#pragma pack(pop)

class Packet
{
public:
    Packet();
    explicit Packet(PacketType type);
    Packet(const uint8_t* data, size_t size);

    void SetType(PacketType type) { m_type = type; }
    PacketType GetType() const { return m_type; }

    void SetClientSequence(uint64_t seq) { m_clientSequence = seq; }
    uint64_t GetClientSequence() const { return m_clientSequence; }

    void SetServerSequence(uint64_t seq) { m_serverSequence = seq; }
    uint64_t GetServerSequence() const { return m_serverSequence; }
    
    size_t GetSize() const { return m_buffer.size(); }
    const uint8_t* GetData() const { return m_buffer.data(); }
    uint8_t* GetData() { return m_buffer.data(); }

    void Clear();
    void Reserve(size_t size);

    template<typename T>
    Packet& operator<<(const T& value)
    {
        static_assert(std::is_trivially_copyable<T>::value, "Type must be trivially copyable");
        const size_t pos = m_buffer.size();
        m_buffer.resize(pos + sizeof(T));
        std::memcpy(&m_buffer[pos], &value, sizeof(T));
        return *this;
    }

    Packet& operator<<(const std::string& value)
    {
        uint16_t len = static_cast<uint16_t>(value.size());
        *this << len;
        const size_t pos = m_buffer.size();
        m_buffer.resize(pos + len);
        std::memcpy(&m_buffer[pos], value.data(), len);
        return *this;
    }

    Packet& operator<<(const Vector2& value)
    {
        return *this << value.x << value.y;
    }

    template<typename T>
    Packet& operator>>(T& value)
    {
        static_assert(std::is_trivially_copyable<T>::value, "Type must be trivially copyable");
        if (m_readPos + sizeof(T) > m_buffer.size())
            return *this;
        std::memcpy(&value, &m_buffer[m_readPos], sizeof(T));
        m_readPos += sizeof(T);
        return *this;
    }

    Packet& operator>>(std::string& value)
    {
        uint16_t len = 0;
        *this >> len;
        if (m_readPos + len > m_buffer.size())
            return *this;
        value.assign(reinterpret_cast<const char*>(&m_buffer[m_readPos]), len);
        m_readPos += len;
        return *this;
    }

    Packet& operator>>(Vector2& value)
    {
        return *this >> value.x >> value.y;
    }

    bool EndOfStream() const { return m_readPos >= m_buffer.size(); }

    std::vector<uint8_t> Serialize() const;
    static std::vector<Packet> DeserializeStream(const uint8_t* data, size_t size, size_t& consumed);

    uint16_t CalculateChecksum() const;
    bool VerifyChecksum() const;

private:
    PacketType m_type = PacketType::None;
    uint64_t m_clientSequence = 0;
    uint64_t m_serverSequence = 0;
    std::vector<uint8_t> m_buffer;
    size_t m_readPos = 0;
};
