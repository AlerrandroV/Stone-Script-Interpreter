#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// The little cryptography `mindstone build` needs to sign Android apps:
// SHA-256, RSA (PKCS#1 v1.5 signatures), X.509 self-signed certificates and
// PEM files. Not constant time: it signs files on the developer's own
// computer, where nobody else measures it.
namespace stone::crypto {

class Sha256 {
public:
    Sha256();
    void update(const void* data, std::size_t size);
    void update(const std::string& data) { update(data.data(), data.size()); }
    std::string finish();  // 32 raw bytes; the object cannot be reused

private:
    void block(const unsigned char* p);
    std::uint32_t h_[8];
    unsigned char buf_[64];
    std::size_t used_ = 0;
    std::uint64_t total_ = 0;
};

std::string sha256(const std::string& data);
std::uint32_t crc32(const std::string& data);

// Bytes from the operating system's secure generator. False if it failed.
bool random_bytes(void* out, std::size_t size);

std::string base64_encode(const std::string& data);
bool base64_decode(const std::string& text, std::string& out);  // skips whitespace

// RSA numbers as unsigned big-endian bytes.
struct RsaKey {
    std::string n, e, d, p, q, dp, dq, qinv;
};

bool rsa_generate(int bits, RsaKey& out, std::string& error);
// RSASSA-PKCS1-v1_5 with SHA-256 over `message`.
std::string rsa_sign_sha256(const RsaKey& key, const std::string& message);
bool rsa_verify_sha256(const std::string& n, const std::string& e, const std::string& message,
                       const std::string& signature);

std::string rsa_public_key_info(const RsaKey& key);   // SubjectPublicKeyInfo, DER
std::string rsa_private_key_info(const RsaKey& key);  // PKCS#8 PrivateKeyInfo, DER

// A signing identity: the private key and its X.509 certificate (DER).
struct SigningKey {
    RsaKey key;
    std::string certificate;
};

// A new 2048-bit key with a self-signed certificate for `common_name`,
// valid from `now` (Unix time) for 50 years.
bool generate_signing_key(const std::string& common_name, std::int64_t now, SigningKey& out, std::string& error);

// PEM text with "PRIVATE KEY" (PKCS#8) and "CERTIFICATE" blocks. Reading also
// accepts "RSA PRIVATE KEY" and ignores anything outside the blocks, like the
// "Bag Attributes" lines `openssl pkcs12 -nodes` writes.
std::string signing_key_to_pem(const SigningKey& key);
bool signing_key_from_pem(const std::string& text, SigningKey& out, std::string& error);

} // namespace stone::crypto
