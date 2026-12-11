#include "PackCrypto.h"

#include <cstring>

#include "third_party/monocypher/monocypher.h"

namespace aiverse::pack {

namespace {
void put64(uint8_t* p, uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = uint8_t(v >> (8 * i)); }
} // namespace

std::array<uint8_t, 24> deriveNonce(uint64_t contentHash, uint8_t chunk, uint64_t offset) {
    // BLAKE2b over (contentHash, chunk, offset) → 24-byte nonce. Structure keeps it unique per
    // distinct blob location within one build; a de-duplicated blob has one (chunk, offset) and so
    // one nonce, which is what lets the single stored ciphertext decode for every entry that shares it.
    uint8_t msg[17];
    put64(msg, contentHash);
    msg[8] = chunk;
    put64(msg + 9, offset);
    std::array<uint8_t, 24> nonce{};
    crypto_blake2b(nonce.data(), nonce.size(), msg, sizeof msg);
    return nonce;
}

std::string sealBytes(const Key& key, const std::array<uint8_t, 24>& nonce, const std::string& plain) {
    std::string out(plain.size() + kPackMacSize, '\0');
    auto* cipher = reinterpret_cast<uint8_t*>(out.data());
    uint8_t* mac = cipher + plain.size();
    crypto_aead_lock(cipher, mac, key.data(), nonce.data(), nullptr, 0,
                     reinterpret_cast<const uint8_t*>(plain.data()), plain.size());
    return out;
}

bool openBytes(const Key& key, const std::array<uint8_t, 24>& nonce, const std::string& sealed, std::string& plain) {
    if (sealed.size() < kPackMacSize) { plain.clear(); return false; }
    const size_t n = sealed.size() - kPackMacSize;
    plain.assign(n, '\0');
    const auto* cipher = reinterpret_cast<const uint8_t*>(sealed.data());
    const uint8_t* mac = cipher + n;
    if (crypto_aead_unlock(reinterpret_cast<uint8_t*>(plain.data()), mac, key.data(), nonce.data(),
                           nullptr, 0, cipher, n) != 0) {
        plain.clear();
        return false;
    }
    return true;
}

} // namespace aiverse::pack
