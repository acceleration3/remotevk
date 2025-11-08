#pragma once

#include <cstdint>
#include <string>
#include <type_traits>

// Forward declaration
class byte_stream;

class byte_view {
public:
    // Construct from a buffer (non-owning view)
    byte_view(const std::uint8_t* data, std::size_t size)
        : m_data(data), m_size(size), m_read_position(0) {}

    // Construct from byte_stream's data (non-owning view)
    explicit byte_view(const byte_stream& bs);

    // Default constructor creates an empty view
    byte_view() : m_data(nullptr), m_size(0), m_read_position(0) {}

    ~byte_view() = default;

    // Read-only operations
    void read_bytes(std::uint8_t* data, std::size_t size);

    std::size_t get_read_position() const {
        return m_read_position;
    }
    void set_read_position(std::size_t position) {
        if (position > m_size) {
            m_read_position = m_size;
        } else {
            m_read_position = position;
        }
    }
    void seek_read(std::size_t position) {
        set_read_position(position);
    }
    void reset_read_position() {
        m_read_position = 0;
    }

    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    T read() {
        T value;
        read_bytes(reinterpret_cast<std::uint8_t*>(&value), sizeof(value));
        return value;
    }

    template <typename T, typename = std::enable_if_t<std::is_enum_v<T>>>
    T read_enum() {
        return static_cast<T>(read<std::underlying_type_t<T>>());
    }

    std::string read_string() {
        std::string value;
        std::size_t size = read<std::size_t>();
        value.resize(size);
        read_bytes(reinterpret_cast<std::uint8_t*>(value.data()), value.size());
        return value;
    }

    std::size_t get_size() const {
        return m_size;
    }
    const std::uint8_t* get_data() const {
        return m_data;
    }
    bool is_empty() const {
        return m_size == 0;
    }
    std::size_t remaining() const {
        return m_size > m_read_position ? m_size - m_read_position : 0;
    }

private:
    const std::uint8_t* m_data;
    std::size_t m_size;
    std::size_t m_read_position;
};
