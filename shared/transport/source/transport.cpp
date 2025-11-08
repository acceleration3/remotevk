#include "transport.h"

transport::transport() = default;

transport::~transport() {
    m_impl.close();
}

bool transport::initialize(const transport_init_data_t& init_data) {
    return m_impl.initialize(init_data);
}

bool transport::send(const std::vector<uint8_t>& data) {
    return m_impl.send(data);
}

bool transport::send_to(int client_id, const std::vector<uint8_t>& data) {
    return m_impl.send_to(client_id, data);
}

bool transport::poll_event(transport_event& event, int timeout_ms) {
    return m_impl.poll_event(event, timeout_ms);
}

bool transport::is_connected() const {
    return m_impl.is_connected();
}

void transport::close() {
    m_impl.close();
}
