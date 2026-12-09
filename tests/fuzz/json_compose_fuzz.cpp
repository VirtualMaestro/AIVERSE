// composeJson / resolveExtends / splitComposed on a set of in-memory files (rules.json with "include"
// and "extends"). The input is split on NUL bytes: part i is the file "i.json", the root is "0.json".
#include "engine/data/JsonCompose.h"

#include "FuzzCommon.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using namespace aiverse;

static int run(const uint8_t* data, size_t size) {
    std::vector<std::string> files(1);
    for (size_t i = 0; i < size; ++i) {
        if (data[i] == 0) { if (files.size() == 16) break; files.emplace_back(); }
        else files.back() += char(data[i]);
    }
    JsonReadText read = [&](const std::string& path, std::string& out) {
        for (size_t i = 0; i < files.size(); ++i)
            if (path == std::to_string(i) + ".json") { out = files[i]; return true; }
        return false;
    };
    try {
        JsonOrigin origin;
        Json doc = composeJson("0.json", read, &origin);
        (void)composedFiles("0.json", read);
        if (needsExtends(doc)) (void)resolveExtends(doc);
        for (auto& [path, part] : splitComposed(doc, origin)) (void)part.dump(2);
    } catch (const JsonError&) {
    } catch (const std::logic_error&) {   // known F2: bad \u escape in Json::parse
        if (!gateKnown()) throw;
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzzGuard([&] { run(data, size); });
}
