#include <iostream>
#include "common/version.hpp"

int main() {
    std::cout << "agario server " << agario::version() << "\n";
    return 0;
}