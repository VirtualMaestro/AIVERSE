// net::parseHttpResponse on arbitrary server bytes (PlainHttp client: status, headers, Content-Length,
// chunked bodies). The first byte says whether the connection has closed.
#include "engine/net/PlainHttp.h"

#include "FuzzCommon.h"

#include <cctype>
#include <cstdint>
#include <string>

static int run(const uint8_t* data, size_t size) {
    if (size < 1) return 0;
    const std::string raw(reinterpret_cast<const char*>(data + 1), size - 1);
    // Known F6: dechunk trusts a 64-bit chunk size; skip chunk-size lines longer than 8 hex digits or with a sign.
    if (gateKnown() && raw.find("hunked") != std::string::npos) {
        const size_t body = raw.find("\r\n\r\n");
        size_t run = 0;
        for (size_t i = body == std::string::npos ? raw.size() : body + 4; i < raw.size(); ++i) {
            const char c = raw[i];
            if (c == '-' || c == '+') return 0;
            run = std::isxdigit(static_cast<unsigned char>(c)) ? run + 1 : 0;
            if (run > 8) return 0;
        }
    }
    aiverse::pack::HttpReply reply;
    (void)aiverse::net::parseHttpResponse(raw, reply, (data[0] & 1) != 0);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzzGuard([&] { run(data, size); });
}
