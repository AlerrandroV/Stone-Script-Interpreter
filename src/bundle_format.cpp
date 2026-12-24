#include "stone/bundle.hpp"

#include <cstdint>
#include <fstream>

// The bundle format itself, shared by the terminal tool and the Android app.
namespace stone {

namespace {

constexpr char kMagic[] = "MSBUNDL1";  // 8 bytes, the last thing in the file
constexpr std::size_t kTrailer = 16;    // u64 size + magic
constexpr std::uint32_t kVersion = 1;
constexpr const char* kManifest = ".mindstone";  // entry with name= and main=
constexpr std::uint64_t kMaxPayload = 256ull << 20;

void put_u32(std::string& s, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

void put_u64(std::string& s, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

std::uint64_t get_le(const std::string& s, std::size_t at, int n) {
    std::uint64_t v = 0;
    for (int i = 0; i < n; ++i) v |= static_cast<std::uint64_t>(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

// Payload size from the trailer at the end of `tail`, or 0 if there is none.
std::uint64_t payload_size(const std::string& tail) {
    if (tail.size() < kTrailer) return 0;
    if (tail.compare(tail.size() - 8, 8, kMagic, 8) != 0) return 0;
    return get_le(tail, tail.size() - kTrailer, 8);
}

bool decode_payload(const std::string& p, Bundle& out, std::string& error) {
    auto bad = [&](const char* why) {
        error = std::string("pacote do jogo corrompido: ") + why;
        return false;
    };
    if (p.size() < 12 || p.compare(0, 4, "MSPK") != 0) return bad("cabeçalho inválido");
    if (get_le(p, 4, 4) != kVersion) return bad("versão desconhecida (gerado por outra versão do mindstone?)");
    std::uint64_t count = get_le(p, 8, 4);
    std::size_t at = 12;
    out = Bundle{};
    for (std::uint64_t i = 0; i < count; ++i) {
        std::string parts[2];
        for (auto& part : parts) {
            if (at + 4 > p.size()) return bad("fim inesperado");
            std::uint64_t n = get_le(p, at, 4);
            at += 4;
            if (n > p.size() - at) return bad("fim inesperado");
            part = p.substr(at, n);
            at += n;
        }
        if (parts[0] == kManifest) {
            std::size_t pos = 0;
            while (pos < parts[1].size()) {
                std::size_t nl = parts[1].find('\n', pos);
                if (nl == std::string::npos) nl = parts[1].size();
                std::string line = parts[1].substr(pos, nl - pos);
                pos = nl + 1;
                std::size_t eq = line.find('=');
                if (eq == std::string::npos) continue;
                std::string key = line.substr(0, eq), val = line.substr(eq + 1);
                if (key == "name") out.name = val;
                if (key == "main") out.main = val;
                if (key == "mode") out.mode = val;
            }
        } else {
            out.files[parts[0]] = std::move(parts[1]);
        }
    }
    if (out.main.empty() || !out.files.count(out.main)) return bad("sem script principal");
    return true;
}

} // namespace

std::string Bundle::storage_id() const {
    std::string id;
    for (char c : name) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                  c == '_' || c == '.';
        id += ok ? c : '_';
    }
    if (id.empty() || id == "." || id == "..") id = "jogo";
    return id;
}

std::string encode_bundle(const Bundle& b) {
    std::string p = "MSPK";
    put_u32(p, kVersion);
    put_u32(p, static_cast<std::uint32_t>(b.files.size() + 1));
    auto entry = [&](const std::string& name, const std::string& data) {
        put_u32(p, static_cast<std::uint32_t>(name.size()));
        p += name;
        put_u32(p, static_cast<std::uint32_t>(data.size()));
        p += data;
    };
    entry(kManifest, "name=" + b.name + "\nmain=" + b.main + "\nmode=" + b.mode + "\n");
    for (const auto& [name, data] : b.files) entry(name, data);
    std::uint64_t size = p.size();
    put_u64(p, size);
    p.append(kMagic, 8);
    return p;
}

bool decode_bundle(const std::string& bytes, Bundle& out, std::string& error) {
    std::uint64_t size = payload_size(bytes);
    if (size == 0) return false;
    if (size > bytes.size() - kTrailer) {
        error = "pacote do jogo corrompido: tamanho inválido";
        return false;
    }
    return decode_payload(bytes.substr(bytes.size() - kTrailer - size, size), out, error);
}

bool read_bundle_from_file(const std::string& path, Bundle& out, std::string& error) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    std::streamoff file_size = in.tellg();
    if (file_size < static_cast<std::streamoff>(kTrailer)) return false;
    std::string tail(kTrailer, '\0');
    in.seekg(file_size - static_cast<std::streamoff>(kTrailer));
    if (!in.read(&tail[0], kTrailer)) return false;
    std::uint64_t size = payload_size(tail);
    if (size == 0) return false;
    if (size > kMaxPayload || size > static_cast<std::uint64_t>(file_size) - kTrailer) {
        error = "pacote do jogo corrompido: tamanho inválido";
        return false;
    }
    std::string payload(size, '\0');
    in.seekg(file_size - static_cast<std::streamoff>(kTrailer + size));
    if (!in.read(&payload[0], static_cast<std::streamsize>(size))) {
        error = "não foi possível ler o pacote do jogo";
        return false;
    }
    return decode_payload(payload, out, error);
}

std::string strip_bundle(const std::string& bytes) {
    std::uint64_t size = payload_size(bytes);
    if (size == 0 || size > bytes.size() - kTrailer) return bytes;
    return bytes.substr(0, bytes.size() - kTrailer - size);
}

} // namespace stone
