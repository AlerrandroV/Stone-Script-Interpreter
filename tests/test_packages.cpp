// The package manager: versions, the index format and installs from a local
// index (files and ZIPs), with the checks that protect the project folder.
#include <fstream>
#include <iterator>
#include <sstream>

#include "check.hpp"
#include "stone/crypto.hpp"
#include "stone/packages.hpp"

using namespace stone;
namespace fs = std::filesystem;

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

std::string sha(const std::string& data) {
    auto d = crypto::sha256(data);
    return hex(std::string(d.begin(), d.end()));
}

void write(const fs::path& p, const std::string& data) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << data;
}

std::string read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

void put(std::string& s, std::uint32_t v, int n) {
    for (int i = 0; i < n; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

// A ZIP with stored (uncompressed) entries.
std::string make_zip(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string z, cd;
    for (const auto& [name, data] : files) {
        std::uint32_t off = static_cast<std::uint32_t>(z.size()), crc = crypto::crc32(data);
        auto size = static_cast<std::uint32_t>(data.size());
        put(z, 0x04034b50, 4);
        put(z, 10, 2), put(z, 0, 2), put(z, 0, 2), put(z, 0, 2), put(z, 0, 2);
        put(z, crc, 4), put(z, size, 4), put(z, size, 4);
        put(z, static_cast<std::uint32_t>(name.size()), 2), put(z, 0, 2);
        z += name + data;
        put(cd, 0x02014b50, 4);
        put(cd, 20, 2), put(cd, 10, 2), put(cd, 0, 2), put(cd, 0, 2), put(cd, 0, 2), put(cd, 0, 2);
        put(cd, crc, 4), put(cd, size, 4), put(cd, size, 4);
        put(cd, static_cast<std::uint32_t>(name.size()), 2), put(cd, 0, 2), put(cd, 0, 2);
        put(cd, 0, 2), put(cd, 0, 2), put(cd, 0, 4), put(cd, off, 4);
        cd += name;
    }
    std::uint32_t cd_off = static_cast<std::uint32_t>(z.size());
    z += cd;
    put(z, 0x06054b50, 4);
    put(z, 0, 2), put(z, 0, 2);
    put(z, static_cast<std::uint32_t>(files.size()), 2), put(z, static_cast<std::uint32_t>(files.size()), 2);
    put(z, static_cast<std::uint32_t>(cd.size()), 4), put(z, cd_off, 4), put(z, 0, 2);
    return z;
}

int run(const fs::path& project, const std::string& index, const std::vector<std::string>& args, std::string& out,
        std::string& err) {
    pkg::Options o;
    o.project_dir = project.string();
    o.index_url = index;
    std::ostringstream so, se;
    int code = pkg::run_command(args, o, so, se);
    out = so.str();
    err = se.str();
    return code;
}

} // namespace

int main() {
    {  // versions and names
        CHECK(pkg::compare_versions("1.10.0", "1.9.2") > 0);
        CHECK(pkg::compare_versions("1.0", "1.0.0") == 0);
        CHECK(pkg::compare_versions("1.0.0-beta", "1.0.0") < 0);
        CHECK(pkg::compare_versions("2.0.0-alpha", "2.0.0-beta") < 0);
        CHECK(pkg::valid_name("caixa_2"));
        CHECK(!pkg::valid_name("Caixa"));
        CHECK(!pkg::valid_name("2caixa"));
        CHECK(!pkg::valid_name("../x"));
        std::string n, v;
        CHECK(pkg::parse_spec("Texto@1.2.0", n, v));
        CHECK_EQ(n, std::string("texto"));
        CHECK_EQ(v, std::string("1.2.0"));
        CHECK(!pkg::parse_spec("texto@", n, v) || v.empty());
        CHECK_EQ(pkg::resolve_url("https://x.org/a/index.txt", "p/main.ss"), std::string("https://x.org/a/p/main.ss"));
        CHECK_EQ(pkg::resolve_url("https://x.org/a/index.txt", "https://y.org/z.zip"), std::string("https://y.org/z.zip"));
        CHECK_EQ(pkg::resolve_url("/tmp/idx/index.txt", "a/b.ss"), std::string("/tmp/idx/a/b.ss"));
    }
    {  // index format
        pkg::Index idx;
        std::string err;
        const std::string h(64, 'a');
        CHECK(pkg::parse_index("format = 1\n[a 1.0.0]\nfile = main.ss a.ss " + h + "\n[a 1.2.0]\nfile = main.ss a.ss " +
                                   h + "\n[a 2.0.0-beta]\nfile = main.ss a.ss " + h + "\n",
                               "i.txt", idx, err));
        CHECK_EQ(idx.find("a")->version, std::string("1.2.0"));
        CHECK_EQ(idx.find("a", "1.0.0")->version, std::string("1.0.0"));
        CHECK(idx.find("b") == nullptr);
        CHECK(!pkg::parse_index("[a 1.0.0]\ndescription = sem arquivos\n", "i", idx, err));
        CHECK(!pkg::parse_index("[a 1.0.0]\nfile = ../fora.ss a.ss " + h + "\n", "i", idx, err));
        CHECK(!pkg::parse_index("[a 1.0.0]\nfile = main.ss a.ss 1234\n", "i", idx, err));
        CHECK(!pkg::parse_index("format = 2\n", "i", idx, err));
        CHECK(!pkg::parse_index("[A 1.0.0]\n", "i", idx, err));
        CHECK(err.find("linha 1") != std::string::npos);
    }

    const fs::path root = make_temp_dir("mindstone-pkg");
    const fs::path reg = root / "registro", proj = root / "projeto";
    fs::create_directories(proj);
    const std::string base = "func Dobro(n)\n  return n * 2\n";
    const std::string use = "var b = import base\nfunc Quatro(n)\n  return b.Dobro(b.Dobro(n))\n";
    write(reg / "base/1.0.0/main.ss", base);
    write(reg / "base/1.1.0/main.ss", base + "// 1.1\n");
    write(reg / "usa/1.0.0/main.ss", use);
    const std::string zip = make_zip({{"repo-1.0/README", "leia"},
                                      {"repo-1.0/lib/main.ss", "var x = 1\n"},
                                      {"repo-1.0/lib/util/extra.ss", "var y = 2\n"}});
    write(reg / "zipado.zip", zip);
    const std::string evil = make_zip({{"../fora.ss", "x"}});
    write(reg / "mau.zip", evil);
    write(reg / "index.txt",
          "format = 1\n"
          "[base 1.0.0]\nfile = main.ss base/1.0.0/main.ss " + sha(base) + "\n"
          "[base 1.1.0]\ndescription = Dobra números\nfile = main.ss base/1.1.0/main.ss " + sha(base + "// 1.1\n") + "\n"
          "[usa 1.0.0]\ndepends = base@1.0.0\nfile = main.ss usa/1.0.0/main.ss " + sha(use) + "\n"
          "[zipado 1.0.0]\narchive = zipado.zip " + sha(zip) + "\npath = lib\n"
          "[mau 1.0.0]\narchive = mau.zip " + sha(evil) + "\n"
          "[errado 1.0.0]\nfile = main.ss base/1.0.0/main.ss " + std::string(64, '0') + "\n");
    const std::string index = (reg / "index.txt").string();
    std::string out, err;

    {  // install with a pinned dependency, then the project file
        CHECK_EQ(run(proj, index, {"install", "usa"}, out, err), 0);
        CHECK_EQ(read(proj / "packages/usa/main.ss"), use);
        CHECK_EQ(read(proj / "packages/base/main.ss"), base);  // 1.0.0, as usa asks
        CHECK(read(proj / "packages.cfg").find("usa@1.0.0") != std::string::npos);
        CHECK(read(proj / "packages.cfg").find("base") == std::string::npos);  // only what was asked for
        CHECK_EQ(run(proj, index, {"list"}, out, err), 0);
        CHECK(out.find("base 1.0.0") != std::string::npos);
        CHECK_EQ(run(proj, index, {"search", "dobra"}, out, err), 0);
        CHECK_EQ(out, std::string("base 1.1.0  Dobra números\n"));
    }
    {  // update moves base to 1.1.0; remove and reinstall from packages.cfg
        CHECK_EQ(run(proj, index, {"update", "base"}, out, err), 0);
        CHECK(read(proj / "packages/base/main.ss").find("1.1") != std::string::npos);
        CHECK_EQ(run(proj, index, {"remove", "usa", "base"}, out, err), 0);
        CHECK(!fs::exists(proj / "packages/usa"));
        CHECK_EQ(run(proj, index, {"install", "usa"}, out, err), 0);
        fs::remove_all(proj / "packages");
        CHECK_EQ(run(proj, index, {"install"}, out, err), 0);
        CHECK(fs::exists(proj / "packages/usa/main.ss"));
        CHECK(fs::exists(proj / "packages/base/main.ss"));
    }
    {  // ZIP: the top folder and path = lib are dropped
        CHECK_EQ(run(proj, index, {"install", "zipado"}, out, err), 0);
        CHECK_EQ(read(proj / "packages/zipado/main.ss"), std::string("var x = 1\n"));
        CHECK_EQ(read(proj / "packages/zipado/util/extra.ss"), std::string("var y = 2\n"));
        CHECK(!fs::exists(proj / "packages/zipado/README"));
    }
    {  // refused: a path out of the folder, a wrong hash, a version conflict
        CHECK_EQ(run(proj, index, {"install", "mau"}, out, err), 1);
        CHECK(err.find("não aceito") != std::string::npos);
        CHECK(!fs::exists(proj / "packages/mau"));
        CHECK(!fs::exists(proj / "fora.ss"));
        CHECK_EQ(run(proj, index, {"install", "errado"}, out, err), 1);
        CHECK(err.find("SHA-256") != std::string::npos);
        CHECK(!fs::exists(proj / "packages/errado"));
        CHECK_EQ(run(proj, index, {"install", "base@1.1.0", "usa", "-U"}, out, err), 1);
        CHECK(err.find("conflito") != std::string::npos);
        CHECK_EQ(run(proj, index, {"install", "nada"}, out, err), 1);
        CHECK_EQ(run(proj, index, {"install", "https"}, out, err), 1);
    }
    {  // remote addresses need a fetcher; only https is accepted
        pkg::Options o;
        o.project_dir = proj.string();
        o.index_url = "https://exemplo.invalid/index.txt";
        std::ostringstream so, se;
        CHECK_EQ(pkg::run_command({"search"}, o, so, se), 1);
        CHECK(se.str().find("sem acesso à rede") != std::string::npos);
        o.index_url = "http://exemplo.invalid/index.txt";
        CHECK_EQ(pkg::run_command({"search"}, o, so, se), 1);
        CHECK(se.str().find("https://") != std::string::npos);
        int calls = 0;
        o.index_url = "https://exemplo.invalid/index.txt";
        o.fetch = [&](const std::string& url, std::string& body, std::string&) {
            ++calls;
            CHECK_EQ(url, std::string("https://exemplo.invalid/index.txt"));
            body = "format = 1\n";
            return true;
        };
        std::ostringstream so2;
        CHECK_EQ(pkg::run_command({"search"}, o, so2, se), 0);
        CHECK_EQ(calls, 1);
        CHECK_EQ(so2.str(), std::string("o índice está vazio\n"));
    }

    std::error_code ec;
    fs::remove_all(root, ec);
    if (g_failures) std::cerr << g_failures << " failure(s)\n";
    return g_failures ? 1 : 0;
}
