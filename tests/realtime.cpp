#include "engine/core/Engine.h"
#include "tools/test/allocation_tracking.h"
#include <array>
int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    lumen::Config c;
    c.model = argv[1];
    c.maxBlock = 512;
    c.capture = lumen::Capture::amplifierOnly;
    c.impulse.resize(4096);
    for (size_t i = 0; i < c.impulse.size(); ++i)
        c.impulse[i] = static_cast<float>(.005 * std::exp(-double(i) / 500));
    lumen::Engine engine(c);
    std::array<float, 1103> input{}, left{}, right{};
    allocation_tracking::run_allocation_test_expect_allocations(
        nullptr,
        [] {
            void *p = std::malloc(137);
            std::free(p);
        },
        nullptr, "tracker self-test");
    allocation_tracking::run_allocation_test_no_allocations(
        nullptr,
        [&] {
            for (int i = 0; i < 100; ++i)
                for (int n : {0, 1, 17, 32, 64, 128, 256, 512, 1103})
                    engine.process(input.data(), left.data(), right.data(), n,
                                   {float(i % 12), -12, i % 2 == 0, i % 3 == 0});
        },
        nullptr, "LUMEN NAM plus FFT cabinet, gains, bypass, variable/oversized blocks");
    return 0;
}
