#include "icd.h"

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

icd::icd() {
    auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    console_sink->set_level(spdlog::level::trace);
    console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [icd] %v");

    auto logger = std::make_shared<spdlog::logger>("icd", console_sink);
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::trace);

    spdlog::set_default_logger(logger);
    spdlog::set_level(spdlog::level::trace);

    transport_init_data_t init_data;
    init_data.shmem_path = "/remotevk_transport";
    init_data.max_clients = 256;
    init_data.queue_capacity = 1024;
    init_data.max_message_size = 64 * 1024;
    init_data.doorbell_client_to_server_path = "/dev/shm/remotevk_doorbell_c2s";
    init_data.doorbell_server_to_client_path = "/dev/shm/remotevk_doorbell_s2c";
    init_data.is_server = false;
    if (!m_transport.initialize(init_data)) {
        spdlog::error("Failed to initialize transport");
        throw std::runtime_error("Failed to initialize transport");
    }
    spdlog::info("Transport initialized successfully");
}

icd::~icd() {
    spdlog::default_logger()->flush();
}
