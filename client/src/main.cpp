#include <iostream>
#include "common/version.hpp"

int main() {
    std::cout << "agario client " << agario::version() << "\n";
    return 0;
}