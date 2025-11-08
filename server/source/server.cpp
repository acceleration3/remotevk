
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include "byte_stream.h"
#include "byte_view.h"
#include "transport.h"

extern bool process_message(int client_id, byte_view& in, byte_stream& out);

int main(int argc, char* argv[]) {

    auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    console_sink->set_level(spdlog::level::trace);
    console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [server] %v");
    auto logger = std::make_shared<spdlog::logger>("server", console_sink);
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::trace);

    spdlog::set_default_logger(logger);
    spdlog::set_level(spdlog::level::trace);

    transport_init_data_t init_data;
#if defined(TRANSPORT_USE_TCP)
    init_data.host = "0.0.0.0";
    init_data.port = 42069;
    init_data.is_server = true;
#elif defined(TRANSPORT_USE_VSOCK)
    init_data.cid = 0;
    init_data.port = 0;
    init_data.is_server = true;
#endif
    transport ipc;
    if (!ipc.initialize(init_data)) {
        spdlog::error("Failed to initialize transport");
        throw std::runtime_error("Failed to initialize transport");
    }
    spdlog::info("Started remotevk server on TCP endpoint {}:{}", init_data.host, init_data.port);

    spdlog::info("Entering event loop");

    byte_stream out;
    bool running = true;
    while (running) {
        transport_event event;
        if (!ipc.poll_event(event, 1000)) {
            continue;
        }

        switch (event.event_type) {
        case transport_event::type::connect: {
            auto* connect = event.get<transport_connect_event>();
            if (connect == nullptr || connect->client_id < 0) {
                spdlog::error("Received invalid connect event");
                break;
            }
            spdlog::info("Client {} connected from {}:{}", connect->client_id,
                         connect->remote_address, connect->remote_port);
            break;
        }
        case transport_event::type::disconnect: {
            auto* disconnect = event.get<transport_disconnect_event>();
            if (disconnect == nullptr || disconnect->client_id < 0) {
                spdlog::error("Received invalid disconnect event");
                break;
            }
            spdlog::info("Client {} disconnected", disconnect->client_id);
            break;
        }
        case transport_event::type::message: {
            auto* message = event.get<transport_message_event>();
            if (message == nullptr || message->client_id < 0) {
                spdlog::error("Received invalid message event");
                break;
            }
            spdlog::info("Received {} bytes from client {}", message->payload.size(),
                         message->client_id);
            byte_view message_view(message->payload.data(), message->payload.size());
            out.clear();
            if (!process_message(message->client_id, message_view, out)) {
                spdlog::error("Failed to process message from client {}", message->client_id);
                break;
            }
            break;
        }
        case transport_event::type::error: {
            auto* error = event.get<transport_error_event>();
            if (error == nullptr || error->client_id < 0) {
                spdlog::error("Received invalid error event");
                break;
            }
            spdlog::error("Transport error (client {}): {}", error->client_id, error->message);
            break;
        }
        case transport_event::type::none:
        default:
            break;
        }
    }

    spdlog::info("Server shutting down");

    return 0;
}
