// Json::parse on arbitrary text (game data, project files, agent/network messages), then every reader
// the loaders use (fx, integer, toDouble, dump) and a dump -> parse round trip.
#include "engine/data/Json.h"

#include "FuzzCommon.h"

#include <cstdint>
#include <stdexcept>
#include <string>

using aiverse::Json;
using aiverse::JsonError;

namespace {
void walk(const Json& j) {
    if (j.isNumber()) {
        try { (void)j.fx(); } catch (const JsonError&) {}
        try { (void)j.integer(); } catch (const JsonError&) {}
        (void)j.toDouble();
    } else if (j.isArray()) {
        for (size_t i = 0; i < j.size(); ++i) walk(j[i]);
    } else if (j.isObject()) {
        for (auto& [k, v] : j.members()) { (void)j.has(k); walk(v); }
    }
}
} // namespace

static int run(const uint8_t* data, size_t size) {
    const std::string text(reinterpret_cast<const char*>(data), size);
    Json j;
    try { j = Json::parse(text); } catch (const JsonError&) { return 0; }
    catch (const std::logic_error&) { if (gateKnown()) return 0; throw; }   // known F2: bad \u escape throws std::stoul's exception
    walk(j);
    // What the editor writes back must read back as the same document.
    for (int indent : {-1, 2}) {
        const std::string out = j.dump(indent);
        Json again;
        try { again = Json::parse(out); } catch (const JsonError&) { __builtin_trap(); }
        if (!(again == j)) __builtin_trap();
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzzGuard([&] { run(data, size); });
}
