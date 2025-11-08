#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

struct transport_connect_event {
    int client_id = -1;
    std::string remote_address;
    uint16_t remote_port = 0;
};

struct transport_disconnect_event {
    int client_id = -1;
};

struct transport_message_event {
    int client_id = -1;
    std::vector<uint8_t> payload;
};

struct transport_error_event {
    int client_id = -1;
    std::string message;
};

struct transport_event {
    enum class type { none, connect, disconnect, message, error };

    type event_type = type::none;
    using payload_t =
        std::variant<std::monostate, transport_connect_event, transport_disconnect_event,
                     transport_message_event, transport_error_event>;
    payload_t payload;

    template <typename T>
    T* get() {
        return std::get_if<T>(&payload);
    }

    template <typename T>
    const T* get() const {
        return std::get_if<T>(&payload);
    }
};
