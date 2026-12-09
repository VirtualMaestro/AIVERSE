// pack::Pack::open + read of every entry on an arbitrary .rpak blob (downloaded packs and chunks).
// The TOC hash is an FNV checksum anyone can recompute, so the harness fixes it up before opening;
// otherwise almost every mutation would stop at the hash check and never reach the TOC parser.
#include "engine/pack/Pack.h"

#include "FuzzCommon.h"

#include <cstdint>
#include <cstring>
#include <string>

#include "third_party/zstd/zstd.h"

using namespace aiverse::pack;

namespace {
uint64_t rd64(const std::string& b, size_t o) { uint64_t v; std::memcpy(&v, b.data() + o, 8); return v; }
void wr64(std::string& b, size_t o, uint64_t v) { std::memcpy(b.data() + o, &v, 8); }

void fixTocHash(std::string& b) {
    if (b.size() < kHeaderSize || std::memcmp(b.data(), "RPAK", 4) != 0) return;
    uint32_t flags; std::memcpy(&flags, b.data() + 8, 4);
    const uint64_t off = rd64(b, 16), stored = rd64(b, 24), raw = rd64(b, 32);
    if (off > b.size() || stored > b.size() - off) return;
    if (!(flags & kFlagTocZstd)) { wr64(b, 40, hashBytes(b.data() + off, size_t(stored))); return; }
    if (raw > (1u << 20)) return;
    std::string toc(size_t(raw), '\0');
    size_t r = ZSTD_decompress(toc.data(), toc.size(), b.data() + off, size_t(stored));
    if (!ZSTD_isError(r) && r == raw) wr64(b, 40, hashBytes(toc.data(), toc.size()));
}
} // namespace

static int run(const uint8_t* data, size_t size) {
    // A split pack: base pack, then its chunk file starting at the first "RPKC" after the header.
    std::string bytes(reinterpret_cast<const char*>(data), size), chunk;
    if (size_t k = bytes.find("RPKC", kHeaderSize); k != std::string::npos) { chunk = bytes.substr(k); bytes.resize(k); }
    fixTocHash(bytes);
    // Known findings, gated so the run looks for new ones:
    // F1 TOC buffer sized from the header before decompression, F4 chunk table offset wraps.
    if (gateKnown() && bytes.size() >= kHeaderSize && (rd64(bytes, 32) > (64u << 20) || rd64(bytes, 56) > (64u << 20))) return 0;
    std::string err;
    auto p = Pack::open(memorySource(std::move(bytes)), &err);
    if (!p) return 0;
    if (!chunk.empty())
        for (size_t i = 1; i <= p->chunks().size(); ++i)
            if (p->attachChunk(i, memorySource(chunk), &err)) break;
    std::string out;
    for (size_t i = 0; i < p->size(); ++i) {
        const Entry& e = p->entry(i);
        if (p->find(e.path) != &e) __builtin_trap();   // entries are sorted and unique
        if (!p->ready(e)) continue;
        if (gateKnown() && e.rawSize > (64u << 20)) continue;   // known F5: Pack::read allocates rawSize before decoding
        (void)p->read(e, out, true);
        (void)p->read(std::string(e.path), out, false);
    }
    (void)p->contains("volume/index.bin");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzzGuard([&] { run(data, size); });
}
