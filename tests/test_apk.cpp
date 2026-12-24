// The Android side of `mindstone build`: hashing, RSA, keys and the APK.
#include <fstream>
#include <iterator>

#include "check.hpp"
#include "stone/apk.hpp"
#include "stone/bundle.hpp"
#include "stone/crypto.hpp"

using namespace stone;

namespace {

std::string hex(const std::string& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (unsigned char c : bytes) {
        out += digits[c >> 4];
        out += digits[c & 15];
    }
    return out;
}

std::string read(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

std::uint32_t le32(const std::string& s, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= std::uint32_t(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

} // namespace

int main() {
    using namespace stone::crypto;
    {  // SHA-256 test vectors (FIPS 180-2)
        CHECK_EQ(hex(sha256("")), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
        CHECK_EQ(hex(sha256("abc")), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        CHECK_EQ(hex(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")),
                 std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
        Sha256 h;  // in pieces that cross the 64-byte blocks
        std::string million(1000000, 'a');
        for (std::size_t at = 0; at < million.size(); at += 999) h.update(million.substr(at, 999));
        CHECK_EQ(hex(h.finish()), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    }
    {  // CRC-32 and base64
        CHECK_EQ(crc32("123456789"), std::uint32_t(0xcbf43926));
        CHECK_EQ(base64_encode("mindstone"), std::string("bWluZHN0b25l"));
        CHECK_EQ(base64_encode("ab"), std::string("YWI="));
        std::string back;
        CHECK(base64_decode("bWlu\nZHN0\r\nb25l", back));
        CHECK_EQ(back, std::string("mindstone"));
        CHECK(!base64_decode("b*", back));
    }
    {  // RSA signatures, and a key that survives a trip through PEM
        SigningKey key;
        std::string error;
        CHECK(generate_signing_key("teste", 1798000000, key, error));
        CHECK_EQ(key.key.n.size(), std::size_t(256));
        std::string sig = rsa_sign_sha256(key.key, "mensagem");
        CHECK(rsa_verify_sha256(key.key.n, key.key.e, "mensagem", sig));
        CHECK(!rsa_verify_sha256(key.key.n, key.key.e, "mensagen", sig));
        sig[10] = static_cast<char>(sig[10] ^ 1);
        CHECK(!rsa_verify_sha256(key.key.n, key.key.e, "mensagem", sig));

        std::string pem = signing_key_to_pem(key);
        SigningKey back;
        CHECK(signing_key_from_pem("Bag Attributes\n  friendlyName: x\n" + pem, back, error));
        CHECK(back.key.n == key.key.n && back.key.d == key.key.d && back.certificate == key.certificate);
        CHECK(!signing_key_from_pem(pem.substr(0, pem.find("-----BEGIN CERTIFICATE")), back, error));
        CHECK(!signing_key_from_pem("-----BEGIN ENCRYPTED PRIVATE KEY-----\nAA==\n-----END ENCRYPTED PRIVATE KEY-----\n",
                                    back, error));
        CHECK(error.find("senha") != std::string::npos);
    }
    {  // package names
        CHECK_EQ(default_android_package("Cobrinha Ação"), std::string("io.github.mindstone.game.cobrinha_acao"));
        CHECK_EQ(default_android_package("2048!"), std::string("io.github.mindstone.game.jogo_2048"));
        CHECK_EQ(default_android_package("日本"), std::string("io.github.mindstone.game.jogo"));
        CHECK(valid_android_package("com.exemplo.jogo_1"));
        CHECK(!valid_android_package("jogo"));
        CHECK(!valid_android_package("com.1jogo"));
        CHECK(!valid_android_package("com..jogo"));
        CHECK(!valid_android_package("com.jo-go"));
    }
    {  // an APK from the stand-in runtime
        const std::string runtime = read(MINDSTONE_TEST_RUNTIME_APK);
        CHECK(looks_like_apk(runtime));
        CHECK(apk_can_run_games(runtime));
        CHECK(!looks_like_apk("PK\x03\x04 not really"));

        Bundle b;
        b.name = "Teste";
        b.main = "main.ss";
        b.files["main.ss"] = ">oi\n";
        ApkRequest req;
        req.runtime = runtime;
        req.game = encode_bundle(b);
        req.label = "Teste Ação";
        req.package = "com.exemplo.teste";
        req.version_code = 42;
        req.version_name = "2.0";
        std::string error;
        CHECK(generate_signing_key("teste", 1798000000, req.key, error));
        ApkResult out;
        CHECK(make_apk(req, out, error));
        CHECK_EQ(error, std::string());
        CHECK_EQ(out.version_code, 42L);
        CHECK_EQ(out.version_name, std::string("2.0"));
        CHECK_EQ(out.min_sdk, 24);
        CHECK(looks_like_apk(out.apk));
        CHECK(apk_can_run_games(out.apk));
        // The old v1 signature is gone, the v2 block sits right before the
        // central directory and the game is inside, stored as is.
        CHECK(out.apk.find("META-INF/CERT.RSA") == std::string::npos);
        CHECK(out.apk.find("assets/game.msb") != std::string::npos);
        CHECK(out.apk.find(req.game) != std::string::npos);
        const std::size_t eocd = out.apk.size() - 22;
        CHECK_EQ(le32(out.apk, eocd), std::uint32_t(0x06054b50));
        const std::size_t cd = le32(out.apk, eocd + 16);
        CHECK_EQ(out.apk.substr(cd - 16, 16), std::string("APK Sig Block 42"));
        std::string package16;  // the manifest's strings are UTF-16
        for (char c : req.package) package16 += std::string(1, c) + '\0';
        CHECK(out.apk.find(package16) != std::string::npos);
        // A library is stored aligned to 16 KiB, so Android can map it.
        const std::size_t lib = out.apk.find("lib/x86_64/libfake.so");
        CHECK(lib != std::string::npos);
        const std::size_t local = lib - 30;
        const std::size_t data = local + 30 + 21 + (static_cast<unsigned char>(out.apk[local + 28]) |
                                                    (static_cast<unsigned char>(out.apk[local + 29]) << 8));
        CHECK_EQ(data % 16384, std::size_t(0));

        // Something that is not a mindstone APK.
        req.runtime = "not a zip";
        CHECK(!make_apk(req, out, error));
    }
    return g_failures == 0 ? 0 : 1;
}
