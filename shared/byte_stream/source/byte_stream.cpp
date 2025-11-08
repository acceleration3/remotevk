#include "byte_stream.h"

#include <stdexcept>

#include <cstring>

void byte_stream::clear() {
    m_data.clear();
    m_write_position = 0;
    m_read_position = 0;
}

void byte_stream::write_bytes(const uint8_t* data, size_t size) {
    // Grow the buffer if writing past the end
    if (m_write_position + size > m_data.size()) {
        m_data.resize(m_write_position + size);
    }

    // Write at the current position, overriding existing bytes
    std::memcpy(m_data.data() + m_write_position, data, size);
    m_write_position += size;
}

void byte_stream::read_bytes(uint8_t* data, size_t size) {
    // Check bounds and clamp size to available data
    if (m_read_position >= m_data.size()) {
        throw std::out_of_range("Read position is out of bounds");
    }

    size_t available = m_data.size() - m_read_position;
    if (size > available) {
        size = available;
    }

    // Read from current position
    std::memcpy(data, m_data.data() + m_read_position, size);
    m_read_position += size;
}

