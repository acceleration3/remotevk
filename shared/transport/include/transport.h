#pragma once

#include <vector>

#include "transport_events.h"

constexpr int TRANSPORT_TIMEOUT_INFINITE = -1;

#define TRANSPORT_USE_TCP

#if defined(TRANSPORT_USE_TCP)
#include "impl/transport_tcp.h"
#elif defined(TRANSPORT_USE_VSOCK)
#include "impl/transport_vsock.h"
#elif defined(TRANSPORT_USE_SHMEM)
#include "impl/transport_shmem.h"
#endif

class transport {
public:
    transport();
    ~transport();

    bool initialize(const transport_init_data_t& init_data);
    bool send(const std::vector<uint8_t>& data);
    bool send_to(int client_id, const std::vector<uint8_t>& data);
    bool poll_event(transport_event& event, int timeout_ms = 1000);
    bool is_connected() const;
    void close();

private:
    transport_impl_t m_impl;
};