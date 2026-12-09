// Writes seed corpora for the fuzz targets from the real writers, so seeds follow the current formats.
// Usage: fuzz_seeds <corpus dir>  (creates pack/, volume/, json_compose/, http_response/ under it)
#include "engine/pack/PackWriter.h"
#include "engine/pack/VolumeFormat.h"
#include "engine/pack/VolumeWriter.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace aiverse;
namespace fs = std::filesystem;

namespace {
fs::path root;
void put(const std::string& dir, const std::string& name, const std::string& bytes) {
    fs::create_directories(root / dir);
    std::ofstream(root / dir / name, std::ios::binary).write(bytes.data(), std::streamsize(bytes.size()));
}
void must(bool ok, const std::string& err) { if (!ok) { std::fprintf(stderr, "fuzz_seeds: %s\n", err.c_str()); std::exit(1); } }

pack::PackWriter sample() {
    pack::PackWriter w;
    std::string e;
    must(w.addData("game.json", R"({"name": "seed", "version": 1, "rules": "rules.json"})", &e), e);
    must(w.addData("rules.json", R"({"types": {"unit": {"hp": 10, "speed": 1.5}}})", &e), e);
    must(w.addData("maps/a.json", std::string(1500, 'a'), &e), e);
    must(w.addData("tex/b.bin", std::string("\x00\x01\x02\x03\xff", 5) + std::string(1200, 'z'), &e), e);
    return w;
}

volume::Field field(uint32_t x, uint32_t y, uint32_t z, volume::Scalar s, uint32_t channels) {
    volume::Field f;
    f.layout.size = {x, y, z};
    f.layout.scalar = s;
    f.layout.channels = channels;
    f.bytes.resize(size_t(f.layout.frameBytes()));
    for (size_t i = 0; i < f.bytes.size(); ++i) f.bytes[i] = uint8_t(i * 7);
    return f;
}

// volume_fuzz input: 16-byte query header, u8 index length + index, blocks (u8 f,l,x,y,z, u16 len, bytes).
std::string volumeInput(const volume::Field& f) {
    std::string in(16, '\0');
    in[0] = 0; in[1] = 0; in[2] = 0x10;  // 1 MiB cache
    in[4] = 1; in[6] = 1; in[8] = 1;     // sample (1,1,1)
    std::string index;
    Archive a(&index);
    auto layout = f.layout;
    volume::detail::index(a, layout);
    in += char(index.size());
    in += index;
    pack::PackWriter w = volume::buildPack(f);
    std::string bytes, e;
    pack::WriteOptions opt; opt.compress = false;
    must(w.writeToString(bytes, opt, nullptr, &e), e);
    auto p = pack::Pack::open(pack::memorySource(bytes), &e);
    must(p != nullptr, e);
    for (size_t i = 0; i < p->size(); ++i) {
        unsigned fr, lv, bx, by, bz;
        const std::string path(p->entry(i).path);
        if (std::sscanf(path.c_str(), "volume/%u/%u/%u_%u_%u.bin", &fr, &lv, &bz, &by, &bx) != 5) continue;
        std::string data;
        must(p->read(p->entry(i), data), p->lastError());
        in += char(fr); in += char(lv); in += char(bx); in += char(by); in += char(bz);
        in += char(data.size() & 0xff); in += char(data.size() >> 8);
        in += data;
    }
    return in;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: fuzz_seeds <corpus dir>\n"); return 2; }
    root = argv[1];
    std::string e, bytes;

    // pack: stored, zstd, split base + chunks (v2 TOC with chunk table), a real volume pack.
    pack::WriteOptions stored; stored.compress = false;
    must(sample().writeToString(bytes, stored, nullptr, &e), e); put("pack", "stored.rpak", bytes);
    pack::WriteOptions zstd; zstd.level = 3;
    must(sample().writeToString(bytes, zstd, nullptr, &e), e); put("pack", "zstd.rpak", bytes);
    pack::SplitOptions split; split.chunkSize = 1024; split.base = {"game.json"};
    std::vector<std::string> chunks;
    must(sample().writeSplit(bytes, chunks, stored, split, nullptr, nullptr, &e), e); put("pack", "split-base.rpak", bytes);
    // pack_fuzz reads "base + chunk" as one input (the chunk starts at its "RPKC" magic).
    for (size_t i = 0; i < chunks.size(); ++i) put("pack", "split-with-chunk" + std::to_string(i + 1), bytes + chunks[i]);
    // Path traversal reproducer: PackWriter keeps ".." and Pack::open accepts it (see extract).
    pack::PackWriter evil;
    must(evil.addData("../escape.txt", "outside the output folder", &e), e);
    must(evil.writeToString(bytes, stored, nullptr, &e), e);
    put("pack", "dotdot-entry.rpak", bytes);
    must(volume::buildPack(field(20, 3, 2, volume::Scalar::U16, 2)).writeToString(bytes, zstd, nullptr, &e), e);
    put("pack", "volume.rpak", bytes);

    // volume
    put("volume", "u8-4x4x4", volumeInput(field(4, 4, 4, volume::Scalar::U8, 1)));
    put("volume", "f32-17x2x1", volumeInput(field(17, 2, 1, volume::Scalar::F32, 1)));
    put("volume", "i16-3ch", volumeInput(field(5, 5, 18, volume::Scalar::I16, 3)));

    // json_compose: files separated by NUL; "0.json" is the root.
    const std::string z(1, '\0');
    put("json_compose", "include", R"({"include": ["1.json", "2.json"], "types": {"a": {"hp": 1}}})" + z +
        R"({"types": {"b": {"extends": "a", "speed": 2}}})" + z + R"({"list": [{"id": "x"}], "scalar": 3})");
    put("json_compose", "extends", R"({"types": {"base": {"abstract": true, "hp": 5, "tags": ["a"]},
        "c": {"extends": ["base"], "hp": 7}}, "abilities": [{"id": "p", "abstract": true, "cd": 1},
        {"id": "q", "extends": "p"}]})");
    put("json_compose", "nested", R"({"include": "1.json"})" + z + R"({"include": ["2.json"], "k": {"x": 1}})" + z + R"({"k": {"y": 2}})");

    // http_response: first byte = connection closed flag.
    put("http_response", "length", std::string("\x01") + "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello");
    put("http_response", "chunked", std::string("\x00", 1) + "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n3\r\nabc\r\n0\r\n\r\n");
    put("http_response", "close", std::string("\x01") + "HTTP/1.0 404 Not Found\r\nServer: x\r\n\r\nmissing");
    put("http_response", "nobody", std::string("\x00", 1) + "HTTP/1.1 204 No Content\r\n\r\n");
    std::printf("fuzz_seeds: wrote %s\n", root.string().c_str());
    return 0;
}
