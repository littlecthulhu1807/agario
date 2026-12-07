#ifndef AGARIO_BUFFER_HPP
#define AGARIO_BUFFER_HPP

#include <cstdint>
#include <memory>
#include <vector>

namespace agario::server {

    // Immutable shared byte buffer: one encoded packet can sit in many clients'
    // send queues without being copied.
    using Buffer = std::shared_ptr<const std::vector<std::uint8_t>>;

}

#endif //AGARIO_BUFFER_HPP
