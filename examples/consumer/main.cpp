// Downstream consumer: proves that find_package(bb-core CONFIG) exports a
// usable target (BB::Core) and that the installed headers are
// self-contained.
#include "bbcore/collections/Bytes.hpp"
#include "bbcore/concurrency/SpscQueue.hpp"
#include "bbcore/fs/FileSystem.hpp"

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

    // The installed fs module resolves paths and performs temp-directory I/O.
    const bbcore::fs::Path joined = bbcore::fs::Path("a") / "b" / "note.txt";
    bool fsOk = joined.asPosix() == "a/b/note.txt";
    const auto temp = bbcore::fs::tempDirectoryPath();
    if (temp.isOk()) {
        const bbcore::fs::Path dir = temp.value() / "bb-core-consumer-fs-check";
        const bbcore::fs::Path probe = dir / "probe.txt";
        const std::string text = "consumer fs check";
        const auto mkdirResult = bbcore::fs::createDirectories(dir);
        const auto writeResult = bbcore::fs::writeText(probe, text);
        const auto readResult = bbcore::fs::readText(probe);
        fsOk = fsOk && mkdirResult.isOk() && writeResult.isOk() && readResult.isOk() &&
               readResult.value() == text;
        (void)bbcore::fs::removeAll(dir);
    } else {
        fsOk = false;
    }
    std::printf("%-12s %s\n", "fs", fsOk ? "ok" : "failed");
    return drainedOne && drained == 5 && fsOk ? 0 : 1;
}
