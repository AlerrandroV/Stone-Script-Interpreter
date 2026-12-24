// The Android side of `mindstone build`: hashing, RSA, keys and the APK.
#include <fstream>
#include <iterator>
#include <sstream>

#include "check.hpp"
#include "stone/apk.hpp"
#include "stone/bundle.hpp"
#include "stone/crypto.hpp"
#include "stone/interpreter.hpp"
#include "stone/natives.hpp"

using namespace stone;

namespace {

using stone::crypto::base64_decode;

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

struct Built {
    int code = -1;
    BuildResult result;
    Bundle bundle;
    std::string err;
};

// Builds a web page (any runtime carries the same bundle) and reads the game back out of it.
Built build(const std::string& root, const std::string& script, const std::vector<std::string>& search = {}) {
    const auto dir = make_temp_dir("mindstone-build");
    BuildOptions o;
    o.root = root;
    o.script = script;
    o.runtime = MINDSTONE_TEST_WEB_STUB;
    o.output = (dir / "jogo.html").string();
    o.search_paths = search;
    Built b;
    std::ostringstream out, err;
    b.code = build_game(o, "", out, err, &b.result);
    b.err = err.str();
    if (b.code == 0) {
        const std::string page = read(b.result.output);
        const std::string open = "<script id=\"mindstone-game\" type=\"application/octet-stream\">";
        const std::size_t at = page.find(open) + open.size();
        std::string bytes, error;
        CHECK(base64_decode(page.substr(at, page.find("</script>", at) - at), bytes));
        CHECK(decode_bundle(bytes, b.bundle, error));
    }
    std::filesystem::remove_all(dir);
    return b;
}

struct TextHost : Host {
    std::string out;
    void print(Interpreter&, const std::string& text, SourceLoc) override { out += text; }
    void command(Interpreter&, const std::string&, const std::string&, SourceLoc) override {}
};

// One frame of a packed game: what it printed, or its error.
std::string play(const Bundle& b) {
    TextHost host;
    Interpreter::Options opts;
    opts.files = std::make_shared<const std::map<std::string, std::string>>(b.files);
    Interpreter in(host, opts);
    register_stdlib(in);
    Diagnostics d(b.main);
    auto inst = in.load_main(Interpreter::kBundlePrefix + b.main, b.files.at(b.main), d);
    if (!inst) return "syntax error";
    try {
        in.run_frame(*inst);
    } catch (const RuntimeError& e) {
        return std::string("error: ") + e.what();
    }
    return host.out;
}

void write(const std::filesystem::path& p, const std::string& text) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

void test_projects() {
    const std::string base = MINDSTONE_TEST_PROJECT, project = base + "/projeto";
    {  // the main script in a folder, a module in the project's folder and packages of both kinds
        const Built b = build(project, project + "/jogo/main.ss", {base + "/global"});
        CHECK_EQ(b.code, 0);
        CHECK_EQ(b.bundle.main, std::string("jogo/main.ss"));
        CHECK(b.bundle.files.count("util.ss") == 1);
        CHECK(b.result.problems.empty());
        CHECK_EQ(play(b.bundle), std::string("`0,0,42 global do projeto"));
    }
    {  // without the global folder the package is missing: a warning, at the line that asks for it
        const Built b = build(project, project + "/jogo/main.ss");
        CHECK_EQ(b.code, 0);
        CHECK_EQ(b.result.problems.size(), std::size_t(1));
        const BuildProblem& p = b.result.problems.at(0);
        CHECK(p.warning);
        CHECK_EQ(p.file, std::string("jogo/main.ss"));
        CHECK_EQ(p.line, 2);
        CHECK(p.message.find("caixa") != std::string::npos);
    }
    const auto tmp = make_temp_dir("mindstone-project");
    {  // errors name the file and the line, in Lua too
        write(tmp / "main.ss", "var util = import util\nvar m = lua.Import(\"mapa\")\n");
        write(tmp / "util.ss", "var a = 1\n?a < 2 < 3\n  >oi\n");
        write(tmp / "mapa.lua", "local M = {}\n\nretur M\n");
        const Built b = build(tmp.string(), (tmp / "main.ss").string());
        CHECK_EQ(b.code, 1);
        CHECK_EQ(b.result.problems.size(), std::size_t(2));
        bool stone = false, lua = false;
        for (const BuildProblem& p : b.result.problems) {
            CHECK(!p.warning && !p.message.empty());
            stone = stone || (p.file == "util.ss" && p.line == 2);
            lua = lua || (p.file == "mapa.lua" && p.line == 3);
        }
        CHECK(stone && lua);
    }
    {  // a script outside the project
        write(tmp / "a/main.ss", ">oi\n");
        std::filesystem::create_directories(tmp / "b");
        CHECK_EQ(build((tmp / "b").string(), (tmp / "a/main.ss").string()).code, 1);
    }
    std::filesystem::remove_all(tmp);
}

} // namespace

int main() {
    test_projects();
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
