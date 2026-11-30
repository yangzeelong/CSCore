// Downstream consumer: proves that find_package(Containers CONFIG) exports a
// usable target (Containers::containers) and that the installed headers are
// self-contained.
#include "containers/collections/Bytes.hpp"
#include "containers/concurrency/SpscQueue.hpp"

#include <cstdio>
#include <string>

int main(int /*argc*/, char** /*argv*/) {
    // Bytes clones and slices share storage: the payload is never copied.
    const containers::Bytes payload = containers::Bytes::Copy(std::string("hello containers"));
    const containers::Bytes slice = payload.slice(0, 5);
    std::printf("%-12s %zu\n", "payload", payload.size());
    std::printf("  slice      : %.*s\n", static_cast<int>(slice.size()),
                reinterpret_cast<const char*>(slice.data()));

    // A queue of byte buffers, then drain it the same way a worker does.
    containers::SpscQueue<containers::Bytes> queue(5);
    for (int i = 0; i < 5; ++i) {
        queue.push(payload);
    }
    std::size_t drained = 0;
    bool drainedOne = false;
    for (;;) {
        containers::Bytes item;
        if (!queue.tryPop(item)) {
            break;
        }
        ++drained;
        drainedOne = true;
    }
    std::printf("  drained    : %zu\n", drained);
    return drainedOne && drained == 5 ? 0 : 1;
}
