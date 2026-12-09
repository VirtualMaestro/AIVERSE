// volume::Reader on a pack with a fuzzed volume/index.bin and fuzzed blocks (downloaded volume packs).
// Input: 16-byte query header, u8 index length + index bytes, then blocks
// (u8 frame, u8 level, u8 x, u8 y, u8 z, u16 length, bytes). The pack itself is written by PackWriter,
// so entry hashes are valid and the reader's checks past the pack layer are what gets exercised.
#include "engine/pack/PackWriter.h"
#include "engine/pack/Volume.h"

#include "FuzzCommon.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>

using namespace aiverse;

namespace {
struct In {
    const uint8_t* d; size_t n, p = 0;
    bool has(size_t k) const { return n - p >= k; }
    uint32_t u(int bytes) { uint32_t v = 0; for (int i = 0; i < bytes && p < n; ++i) v |= uint32_t(d[p++]) << (8 * i); return v; }
    std::string take(size_t k) { k = std::min(k, n - p); std::string s(reinterpret_cast<const char*>(d + p), k); p += k; return s; }
};
} // namespace

static int run(const uint8_t* data, size_t size) {
    In in{data, size};
    if (!in.has(17)) return 0;
    const size_t cache = in.u(4) % (4u << 20);
    const uint32_t sx = in.u(2), sy = in.u(2), sz = in.u(2), channel = in.u(1), frame = in.u(1), level = in.u(1);
    in.p = 16;
    pack::PackWriter w;
    std::string err;
    (void)w.addData("volume/index.bin", in.take(in.u(1)), &err);
    while (in.has(7)) {
        volume::Block b{in.u(1) % 4, in.u(1) % 4, in.u(1) % 4, in.u(1) % 4, in.u(1) % 4};
        (void)w.addData(b.path(), in.take(in.u(2)), &err);
    }
    pack::WriteOptions opt;
    opt.compress = false;
    opt.threads = 1;
    std::string bytes;
    if (!w.writeToString(bytes, opt, nullptr, &err)) return 0;
    std::shared_ptr<pack::Pack> p(pack::Pack::open(pack::memorySource(std::move(bytes)), &err).release());
    if (!p) __builtin_trap();   // PackWriter output must always open
    try {
        volume::Reader r(p, cache);
        (void)r.sample(sx, sy, sz, channel, frame, level);
        (void)r.sample(0, 0, 0);
        volume::Field f = r.frame(frame, level, 1u << 20);
        f.validate();
        (void)f.sample(sx % f.layout.size.x, sy % f.layout.size.y, sz % f.layout.size.z, channel);
    } catch (const std::logic_error&) {
    } catch (const std::runtime_error&) {
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzzGuard([&] { run(data, size); });
}
