#include "stream_hh/universal_hash.hpp"

#include <iostream>

int main()
{
    std::cout << "stream-heavy-hitters: build OK\n";
    const stream_hh::UniversalHash hash{42};
    std::cout << "UniversalHash: key=192.0.2.1, width=" << hash.width()
              << ", column=" << hash("192.0.2.0") << '\n';
    return 0;
}
