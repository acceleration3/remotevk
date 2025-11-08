#include "byte_view.h"

#include <cstring>
#include <stdexcept>

#include "byte_stream.h"

byte_view::byte_view(const byte_stream& bs)
    : m_data(bs.get_data()), m_size(bs.get_size()), m_read_position(0) {}

void byte_view::read_bytes(uint8_t* data, size_t size) {
    // Check bounds and clamp size to available data
    if (m_read_position >= m_size) {
        throw std::out_of_range("Read position is out of bounds");
    }

    size_t available = m_size - m_read_position;
    if (size > available) {
        size = available;
    }

    // Read from current position
    std::memcpy(data, m_data + m_read_position, size);
    m_read_position += size;
}
