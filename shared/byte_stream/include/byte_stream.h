#pragma once

#include <cstdint>
#include <type_traits>
#include <vector>

#include <string>

class byte_stream {
public:
    byte_stream() = default;
    ~byte_stream() = default;

    void clear();
    void write_bytes(const uint8_t* data, size_t size);
    void read_bytes(uint8_t* data, size_t size);

    std::size_t get_write_position() const {
        return m_write_position;
    }
    void set_write_position(std::size_t position) {
        m_write_position = position;
    }
    void seek_write(std::size_t position) {
        m_write_position = position;
    }
    std::size_t get_read_position() const {
        return m_read_position;
    }
    void set_read_position(std::size_t position) {
        m_read_position = position;
    }
    void seek_read(std::size_t position) {
        m_read_position = position;
    }
    void reset_write_position() {
        m_write_position = 0;
    }
    void reset_read_position() {
        m_read_position = 0;
    }

    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    void write(T value) {
        write_bytes(reinterpret_cast<const uint8_t*>(&value), sizeof(value));
    }
    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    T read() {
        T value;
        read_bytes(reinterpret_cast<uint8_t*>(&value), sizeof(value));
        return value;
    }

    template <typename T, typename = std::enable_if_t<std::is_enum_v<T>>>
    void write_enum(T value) {
        write<std::underlying_type_t<T>>(static_cast<std::underlying_type_t<T>>(value));
    }
    template <typename T, typename = std::enable_if_t<std::is_enum_v<T>>>
    T read_enum() {
        return static_cast<T>(read<std::underlying_type_t<T>>());
    }

    void write_string(const std::string& value) {
        write<std::size_t>(value.size());
        write_bytes(reinterpret_cast<const uint8_t*>(value.data()), value.size());
    }

    std::string read_string() {
        std::string value;
        std::size_t size = read<std::size_t>();
        value.resize(size);
        read_bytes(reinterpret_cast<uint8_t*>(value.data()), value.size());
        return value;
    }

    std::size_t get_size() const {
        return m_data.size();
    }
    const uint8_t* get_data() const {
        return m_data.data();
    }
    uint8_t* get_data() {
        return m_data.data();
    }
    bool is_empty() const {
        return m_data.empty();
    }

private:
    std::vector<uint8_t> m_data;
    std::size_t m_write_position = 0;
    std::size_t m_read_position = 0;
};
