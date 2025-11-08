#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <deque>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>

#include "../transport_events.h"

// Platform-specific includes
#ifdef __linux__
#include <errno.h>
#include <fcntl.h>
#include <linux/vm_sockets.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

struct vsock_settings {
    uint32_t cid = 0;
    uint32_t port = 0;
    bool is_server = false;
};

// VSOCK transport implementation
struct vsock_transport_impl_t {
    bool initialize(const vsock_settings& settings) {
        m_settings = settings;
        m_is_server = settings.is_server;

        spdlog::trace("[vsock] initialize() called, is_server={}, cid={}, port={}", m_is_server,
                      m_settings.cid, m_settings.port);

        if (m_initialized) {
            spdlog::debug("[vsock] Already initialized, returning true");
            return true;
        }

        m_socket_fd = socket(AF_VSOCK, SOCK_STREAM, 0);
        if (m_socket_fd < 0) {
            spdlog::error("[vsock] Failed to create socket: {}", strerror(errno));
            return false;
        }
        spdlog::trace("[vsock] Created socket, fd={}", m_socket_fd);

        if (m_is_server) {
            spdlog::trace("[vsock] Server mode: binding to port {}", m_settings.port);
            // Server mode: bind and listen
            sockaddr_vm addr{};
            addr.svm_family = AF_VSOCK;
            addr.svm_port = m_settings.port;
            addr.svm_cid = VMADDR_CID_ANY;

            if (bind(m_socket_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
                spdlog::error("[vsock] Failed to bind to port {}: {}", m_settings.port,
                              strerror(errno));
                close();
                return false;
            }
            spdlog::trace("[vsock] Bound to port {}", m_settings.port);

            if (listen(m_socket_fd, 16) < 0) {
                spdlog::error("[vsock] Failed to listen: {}", strerror(errno));
                close();
                return false;
            }
            spdlog::trace("[vsock] Listening for connections");

            if (!set_non_blocking(m_socket_fd)) {
                close();
                return false;
            }
        } else {
            spdlog::trace("[vsock] Client mode: connecting to cid={}, port={}", m_settings.cid,
                          m_settings.port);
            // Client mode: connect
            sockaddr_vm addr{};
            addr.svm_family = AF_VSOCK;
            addr.svm_port = m_settings.port;
            addr.svm_cid = m_settings.cid;

            if (connect(m_socket_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
                spdlog::error("[vsock] Failed to connect to cid={}, port={}: {}", m_settings.cid,
                              m_settings.port, strerror(errno));
                close();
                return false;
            }
            spdlog::debug("[vsock] Connected to cid={}, port={}", m_settings.cid, m_settings.port);
            register_client(m_socket_fd, 0, addr);
            enqueue_connect_event(m_clients.at(0));
        }

        m_initialized = true;
        spdlog::debug("[vsock] Initialization complete");
        return true;
    }

    bool poll_event(transport_event& event, int timeout_ms) {
        if (!m_initialized) {
            spdlog::warn("[vsock] poll_event() called before initialization");
            return false;
        }

        if (!m_event_queue.empty()) {
            event = std::move(m_event_queue.front());
            m_event_queue.pop_front();
            return true;
        }

        std::vector<pollfd> fds;
        std::vector<int> fd_to_client;
        fds.reserve(1 + m_clients.size());
        fd_to_client.reserve(1 + m_clients.size());

        if (m_is_server) {
            pollfd listen_fd{};
            listen_fd.fd = m_socket_fd;
            listen_fd.events = POLLIN;
            fds.push_back(listen_fd);
            fd_to_client.push_back(-1);
        }

        for (auto& [client_id, client] : m_clients) {
            pollfd client_fd{};
            client_fd.fd = client.fd;
            client_fd.events = POLLIN | POLLHUP | POLLERR;
            fds.push_back(client_fd);
            fd_to_client.push_back(client_id);
        }

        int ret = ::poll(fds.data(), static_cast<nfds_t>(fds.size()), timeout_ms);
        if (ret < 0) {
            spdlog::error("[vsock] poll() failed: {}", strerror(errno));
            enqueue_error_event(-1, "poll failed");
            return dequeue_event(event);
        }
        if (ret == 0) {
            return false; // timeout
        }

        for (size_t i = 0; i < fds.size(); ++i) {
            short revents = fds[i].revents;
            if (revents == 0) {
                continue;
            }

            int client_id = fd_to_client[i];
            if (client_id == -1) {
                if (revents & POLLIN) {
                    accept_new_connections();
                }
                if (revents & (POLLERR | POLLHUP)) {
                    spdlog::warn("[vsock] Listening socket reported error/hup");
                    enqueue_error_event(-1, "listening socket error");
                }
                continue;
            }

            auto it = m_clients.find(client_id);
            if (it == m_clients.end()) {
                continue;
            }

            client_state& client = it->second;
            if (revents & (POLLHUP | POLLERR | POLLNVAL)) {
                spdlog::debug("[vsock] Client {} disconnected (event mask: {})", client_id,
                              revents);
                teardown_client(client_id);
                continue;
            }

            if (revents & POLLIN) {
                process_client_data(client_id, client);
            }
        }

        return dequeue_event(event);
    }

    bool send(const std::vector<uint8_t>& data) {
        if (m_is_server) {
            spdlog::warn("[vsock] send() called on server without client_id, use send_to() instead");
            return false;
        }
        return send_to(0, data);
    }

    bool send_to(int client_id, const std::vector<uint8_t>& data) {
        auto it = m_clients.find(client_id);
        if (it == m_clients.end()) {
            spdlog::warn("[vsock] send_to() failed: client {} not found", client_id);
            return false;
        }
        return send_on_fd(it->second.fd, data);
    }

    bool disconnect(int client_id) {
        auto it = m_clients.find(client_id);
        if (it == m_clients.end()) {
            return false;
        }
        teardown_client(client_id);
        return true;
    }

    bool is_connected() const {
        if (m_is_server) {
            return !m_clients.empty();
        }
        return m_initialized && m_clients.find(0) != m_clients.end();
    }

    void close() {
        spdlog::trace("[vsock] close() called");

        for (auto& [client_id, client] : m_clients) {
            (void)client_id;
            ::close(client.fd);
        }
        m_clients.clear();
        m_next_client_id = 1;

        if (m_socket_fd >= 0) {
            ::close(m_socket_fd);
            m_socket_fd = -1;
        }

        m_initialized = false;
        m_event_queue.clear();
        spdlog::debug("[vsock] Closed");
    }

    void handle_loop_tick() {
        // Placeholder for future hook, no-op for now.
    }

private:
    struct client_state {
        int fd = -1;
        int id = -1;
        sockaddr_vm remote_addr{};
        std::string remote_address_string;
        uint32_t remote_cid = 0;
        uint32_t remote_port = 0;
        std::array<uint8_t, sizeof(uint32_t)> size_buffer{};
        size_t size_bytes_read = 0;
        uint32_t expected_size = 0;
        std::vector<uint8_t> message_buffer;
        size_t message_bytes_read = 0;
        bool waiting_for_size = true;
    };

    bool dequeue_event(transport_event& event) {
        if (m_event_queue.empty()) {
            return false;
        }
        event = std::move(m_event_queue.front());
        m_event_queue.pop_front();
        return true;
    }

    static bool set_non_blocking(int fd) {
        int current_flags = fcntl(fd, F_GETFL, 0);
        if (current_flags < 0) {
            spdlog::error("[vsock] Failed to get socket flags: {}", strerror(errno));
            return false;
        }
        if (fcntl(fd, F_SETFL, current_flags | O_NONBLOCK) < 0) {
            spdlog::error("[vsock] Failed to set non-blocking mode: {}", strerror(errno));
            return false;
        }
        return true;
    }

    void register_client(int fd, int client_id, const sockaddr_vm& addr) {
        client_state state{};
        state.fd = fd;
        state.id = client_id;
        state.remote_addr = addr;
        state.remote_cid = addr.svm_cid;
        state.remote_port = addr.svm_port;
        state.remote_address_string = "cid:" + std::to_string(addr.svm_cid);
        state.waiting_for_size = true;
        state.size_bytes_read = 0;
        state.expected_size = 0;
        state.message_bytes_read = 0;
        state.message_buffer.clear();
        m_clients[client_id] = std::move(state);
    }

    void accept_new_connections() {
        if (!m_is_server) {
            return;
        }

        while (true) {
            sockaddr_vm client_addr{};
            socklen_t addr_len = sizeof(client_addr);
            int client_fd =
                accept(m_socket_fd, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
            if (client_fd < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }
                spdlog::error("[vsock] Failed to accept connection: {}", strerror(errno));
                enqueue_error_event(-1, "accept failed");
                break;
            }

            if (!set_non_blocking(client_fd)) {
                ::close(client_fd);
                continue;
            }

            int client_id = m_next_client_id++;
            register_client(client_fd, client_id, client_addr);
            spdlog::debug("[vsock] Accepted client connection, id={}, fd={}", client_id, client_fd);
            enqueue_connect_event(m_clients.at(client_id));
        }
    }

    void process_client_data(int client_id, client_state& client) {
        bool keep_reading = true;
        while (keep_reading) {
            if (client.waiting_for_size) {
                keep_reading = read_size_header(client_id, client);
            } else {
                keep_reading = read_message_payload(client_id, client);
            }
        }
    }

    bool read_size_header(int client_id, client_state& client) {
        ssize_t bytes = ::recv(
            client.fd, reinterpret_cast<char*>(client.size_buffer.data()) + client.size_bytes_read,
            sizeof(uint32_t) - client.size_bytes_read, 0);
        if (bytes == 0) {
            spdlog::debug("[vsock] Client {} closed connection while reading size header",
                          client_id);
            teardown_client(client_id);
            return false;
        }
        if (bytes < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return false;
            }
            spdlog::error("[vsock] Failed to read size header from client {}: {}", client_id,
                          strerror(errno));
            teardown_client(client_id);
            return false;
        }

        client.size_bytes_read += static_cast<size_t>(bytes);
        if (client.size_bytes_read < sizeof(uint32_t)) {
            return false;
        }

        uint32_t size = 0;
        std::memcpy(&size, client.size_buffer.data(), sizeof(uint32_t));
        client.expected_size = size;
        client.message_buffer.resize(size);
        client.message_bytes_read = 0;
        client.waiting_for_size = false;
        return client.expected_size == 0; // if zero-length payload, continue to process message
    }

    bool read_message_payload(int client_id, client_state& client) {
        if (client.expected_size == 0) {
            generate_message_event(client_id, client);
            return false;
        }

        ssize_t bytes = ::recv(client.fd, client.message_buffer.data() + client.message_bytes_read,
                               client.expected_size - client.message_bytes_read, 0);
        if (bytes == 0) {
            spdlog::debug("[vsock] Client {} closed connection during payload read", client_id);
            teardown_client(client_id);
            return false;
        }
        if (bytes < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return false;
            }
            spdlog::error("[vsock] Failed to read payload from client {}: {}", client_id,
                          strerror(errno));
            teardown_client(client_id);
            return false;
        }

        client.message_bytes_read += static_cast<size_t>(bytes);
        if (client.message_bytes_read < client.expected_size) {
            return false;
        }

        generate_message_event(client_id, client);
        return true;
    }

    void generate_message_event(int client_id, client_state& client) {
        transport_event event;
        event.event_type = transport_event::type::message;
        transport_message_event message;
        message.client_id = client_id;
        message.payload = std::move(client.message_buffer);
        client.message_buffer.clear();
        client.message_buffer.shrink_to_fit();

        client.waiting_for_size = true;
        client.size_bytes_read = 0;
        client.expected_size = 0;
        client.message_bytes_read = 0;

        event.payload = message;
        m_event_queue.push_back(std::move(event));
    }

    void enqueue_connect_event(const client_state& client) {
        transport_event event;
        event.event_type = transport_event::type::connect;
        transport_connect_event data;
        data.client_id = client.id;
        data.remote_address = client.remote_address_string;
        data.remote_port = static_cast<uint16_t>(client.remote_port);
        event.payload = data;
        m_event_queue.push_back(std::move(event));
    }

    void enqueue_disconnect_event(int client_id) {
        transport_event event;
        event.event_type = transport_event::type::disconnect;
        transport_disconnect_event data;
        data.client_id = client_id;
        event.payload = data;
        m_event_queue.push_back(std::move(event));
    }

    void enqueue_error_event(int client_id, const std::string& message) {
        transport_event event;
        event.event_type = transport_event::type::error;
        transport_error_event data;
        data.client_id = client_id;
        data.message = message;
        event.payload = data;
        m_event_queue.push_back(std::move(event));
    }

    void teardown_client(int client_id) {
        auto it = m_clients.find(client_id);
        if (it == m_clients.end()) {
            return;
        }

        client_state& client = it->second;
        ::close(client.fd);
        enqueue_disconnect_event(client_id);
        m_clients.erase(it);
    }

    bool send_on_fd(int fd, const std::vector<uint8_t>& data) {
        if (fd < 0) {
            return false;
        }

        uint32_t size = static_cast<uint32_t>(data.size());
        ssize_t sent = ::send(fd, &size, sizeof(size), 0);
        if (sent != sizeof(size)) {
            spdlog::error("[vsock] Failed to send size header (fd={}): {}", fd,
                          sent < 0 ? strerror(errno) : "partial write");
            return false;
        }

        size_t total_sent = 0;
        while (total_sent < data.size()) {
            sent = ::send(fd, data.data() + total_sent, data.size() - total_sent, 0);
            if (sent < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    continue;
                }
                spdlog::error("[vsock] Failed to send data (fd={}): {}", fd, strerror(errno));
                return false;
            }
            total_sent += static_cast<size_t>(sent);
        }
        return true;
    }

    vsock_settings m_settings;
    bool m_initialized = false;
    bool m_is_server = false;
    int m_socket_fd = -1;
    std::unordered_map<int, client_state> m_clients;
    int m_next_client_id = 1;
    std::deque<transport_event> m_event_queue;
};

using transport_impl_t = vsock_transport_impl_t;
using transport_init_data_t = vsock_settings;
