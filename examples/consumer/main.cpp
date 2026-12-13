// Downstream consumer: proves that find_package(bb-core CONFIG) exports a
// usable target (BB::Core) and that the installed headers are
// self-contained.
#include "bbcore/collections/Bytes.hpp"
#include "bbcore/concurrency/SpscQueue.hpp"

#include <cstdio>
#include <string>

int main(int /*argc*/, char** /*argv*/) {
    // Bytes clones and slices share storage: the payload is never copied.
    const bbcore::Bytes payload = bbcore::Bytes::Copy(std::string("hello containers"));
    const bbcore::Bytes slice = payload.slice(0, 5);
    std::printf("%-12s %zu\n", "payload", payload.size());
    std::printf("  slice      : %.*s\n", static_cast<int>(slice.size()),
                reinterpret_cast<const char*>(slice.data()));

    // A queue of byte buffers, then drain it the same way a worker does.
    bbcore::SpscQueue<bbcore::Bytes> queue(5);
    for (int i = 0; i < 5; ++i) {
        queue.push(payload);
    }
    std::size_t drained = 0;
    bool drainedOne = false;
    for (;;) {
        bbcore::Bytes item;
        if (!queue.tryPop(item)) {
            break;
        }
        ++drained;
        drainedOne = true;
    }
    std::printf("  drained    : %zu\n", drained);
    return drainedOne && drained == 5 ? 0 : 1;
}
