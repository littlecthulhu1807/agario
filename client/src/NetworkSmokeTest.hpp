#ifndef AGARIO_NETWORKSMOKETEST_HPP
#define AGARIO_NETWORKSMOKETEST_HPP

#include <cstdint>
#include <string>

namespace agario::client {

    // Temporary blocking TCP handshake + UDP echo against the server.
    // Replaced in step 8 by a non-blocking network layer polled every frame.
    void networkSmokeTest(const std::string& host, std::uint16_t port);

}  // namespace agario::client


#endif //AGARIO_NETWORKSMOKETEST_HPP
