#ifndef AGARIO_PROTOCOLERROR_HPP
#define AGARIO_PROTOCOLERROR_HPP

#include <stdexcept>

namespace agario::net {

    // Thrown for malformed or oversized packets. Whoever receives network data
    // must catch this and drop the packet (or the client), never crash.
    class ProtocolError : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };

}  // namespace agario::net

#endif //AGARIO_PROTOCOLERROR_HPP
