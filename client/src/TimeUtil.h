#ifndef AGARIO_TIMEUTIL_H
#define AGARIO_TIMEUTIL_H


#include <chrono>

namespace agario::client {

    // Seconds on the steady clock; the one time base used for snapshot arrival
    // stamps and interpolation.
    inline double nowSeconds() {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }

}


#endif //AGARIO_TIMEUTIL_H
