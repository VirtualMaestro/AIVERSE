// net::parseHttpResponse on arbitrary server bytes (PlainHttp client: status, headers, Content-Length,
// chunked bodies). The first byte says whether the connection has closed.
#include "engine/net/PlainHttp.h"

#include "FuzzCommon.h"

#include <cstdint>
#include <string>

static int run(const uint8_t* data, size_t size) {
    if (size < 1) return 0;
    const std::string raw(reinterpret_cast<const char*>(data + 1), size - 1);
    aiverse::pack::HttpReply reply;
    (void)aiverse::net::parseHttpResponse(raw, reply, (data[0] & 1) != 0);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzzGuard([&] { run(data, size); });
}
