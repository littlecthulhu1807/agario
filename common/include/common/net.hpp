#ifndef AGARIO_NET_HPP
#define AGARIO_NET_HPP

#include <cstdint>

namespace agario::net {

//TCP and UDP are separate port spaces, so one number can serve both
constexpr std::int16_t kDefaultPort = 7777;

}


#endif //AGARIO_NET_HPP
