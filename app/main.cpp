#include "stream_hh/universal_hash.hpp"
#include "stream_hh/count_min_sketch.hpp"

#include <iostream>
#include <string_view>

int main()
{
    std::cout << "stream-heavy-hitters: build OK\n";
    const stream_hh::UniversalHash hash{42};
    constexpr std::string_view key = "192.0.2.0";
    std::cout << "UniversalHash: key=" << key << ", width=" << hash.width()
              << ", column=" << hash(key) << '\n';

    stream_hh::CountMinSketch cms{42};
    for (const auto item : {"192.0.2.0", "192.0.2.1", "192.0.2.0",
                            "192.0.2.2", "192.0.2.1", "192.0.2.0"}) {
        cms.update(item);
    }
    std::cout << "CMS: width=" << cms.width() << ", depth=" << cms.depth()
              << ", total_count=" << cms.total_count() << '\n';
    for (const auto item : {"192.0.2.0", "192.0.2.1", "192.0.2.2"}) {
        std::cout << "CMS estimate: key=" << item
                  << ", count=" << cms.estimate(item) << '\n';
    }
    return 0;
}
