#include "stone/apk.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace stone {

const char kApkRuntimeMarker[] = "assets/mindstone-runtime.txt";

namespace {

// ---------------------------------------------------------------- bytes

std::uint32_t rd(const std::string& s, std::size_t at, int n) {
    std::uint32_t v = 0;
    for (int i = 0; i < n; ++i) v |= std::uint32_t(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

void wr(std::string& s, std::size_t at, std::uint32_t v, int n) {
    for (int i = 0; i < n; ++i) s[at + i] = static_cast<char>((v >> (8 * i)) & 0xff);
}

void put(std::string& s, std::uint64_t v, int n) {
    for (int i = 0; i < n; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

// u32 length + bytes, the building block of the v2 signature.
std::string lp(const std::string& data) {
    std::string s;
    put(s, data.size(), 4);
    return s + data;
}

// ---------------------------------------------------------------- ZIP

struct ZipEntry {
    std::string name;
    std::uint16_t version_made = 20, version_needed = 20, flags = 0, method = 0, time = 0, date = 0;
    std::uint32_t crc = 0, usize = 0, external_attr = 0;
    std::uint16_t internal_attr = 0;
    std::string data;  // as stored (compressed or not)
};

constexpr std::uint32_t kLocalSig = 0x04034b50, kCentralSig = 0x02014b50, kEndSig = 0x06054b50;

// Finds the end of central directory record. Returns its offset or npos.
std::size_t find_eocd(const std::string& z) {
    if (z.size() < 22) return std::string::npos;
    std::size_t lowest = z.size() > 22 + 0xffff ? z.size() - 22 - 0xffff : 0;
    for (std::size_t at = z.size() - 22 + 1; at-- > lowest;) {
        if (rd(z, at, 4) == kEndSig && at + 22 + rd(z, at + 20, 2) == z.size()) return at;
    }
    return std::string::npos;
}

bool read_zip(const std::string& z, std::vector<ZipEntry>& out, std::string& error) {
    std::size_t eocd = find_eocd(z);
    if (eocd == std::string::npos) {
        error = "não é um arquivo ZIP/APK";
        return false;
    }
    std::uint32_t count = rd(z, eocd + 10, 2), cd_size = rd(z, eocd + 12, 4), cd_off = rd(z, eocd + 16, 4);
    if (rd(z, eocd + 4, 2) != 0 || count == 0xffff || cd_off == 0xffffffffu || cd_off + std::uint64_t(cd_size) > eocd) {
        error = "ZIP em formato não suportado (dividido ou ZIP64)";
        return false;
    }
    std::size_t at = cd_off;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (at + 46 > eocd || rd(z, at, 4) != kCentralSig) {
            error = "diretório central do ZIP corrompido";
            return false;
        }
        ZipEntry e;
        e.version_made = static_cast<std::uint16_t>(rd(z, at + 4, 2));
        e.version_needed = static_cast<std::uint16_t>(rd(z, at + 6, 2));
        e.flags = static_cast<std::uint16_t>(rd(z, at + 8, 2));
        e.method = static_cast<std::uint16_t>(rd(z, at + 10, 2));
        e.time = static_cast<std::uint16_t>(rd(z, at + 12, 2));
        e.date = static_cast<std::uint16_t>(rd(z, at + 14, 2));
        e.crc = rd(z, at + 16, 4);
        std::uint32_t csize = rd(z, at + 20, 4);
        e.usize = rd(z, at + 24, 4);
        std::uint32_t nlen = rd(z, at + 28, 2), xlen = rd(z, at + 30, 2), clen = rd(z, at + 32, 2);
        e.internal_attr = static_cast<std::uint16_t>(rd(z, at + 36, 2));
        e.external_attr = rd(z, at + 38, 4);
        std::uint32_t local = rd(z, at + 42, 4);
        if (at + 46 + nlen > eocd || csize == 0xffffffffu || local == 0xffffffffu) {
            error = "ZIP em formato não suportado (ZIP64)";
            return false;
        }
        if (e.flags & 1) {
            error = "o APK tem arquivos criptografados";
            return false;
        }
        e.name = z.substr(at + 46, nlen);
        at += 46 + nlen + xlen + clen;
        if (local + 30ull > cd_off || rd(z, local, 4) != kLocalSig) {
            error = "entrada do ZIP corrompida: " + e.name;
            return false;
        }
        std::uint64_t data = local + 30ull + rd(z, local + 26, 2) + rd(z, local + 28, 2);
        if (data + csize > cd_off) {
            error = "entrada do ZIP corrompida: " + e.name;
            return false;
        }
        e.data = z.substr(static_cast<std::size_t>(data), csize);
        out.push_back(std::move(e));
    }
    return true;
}

// Writes the entries with data of stored files aligned: native libraries to
// 16 KiB (mapped straight from the APK), the rest to 4 bytes, like
// zipalign. Padding goes in an extra field (0xd935, as apksigner does).
// Returns the ZIP; cd_offset and eocd_offset get where those start.
std::string write_zip(const std::vector<ZipEntry>& entries, std::size_t& cd_offset, std::size_t& eocd_offset) {
    std::string z, cd;
    for (const auto& e : entries) {
        const std::size_t local = z.size();
        const std::uint16_t flags = e.flags & ~std::uint16_t(0x08);  // sizes are in the header, no descriptor
        std::string extra;
        if (e.method == 0) {
            const bool lib = e.name.rfind("lib/", 0) == 0 && e.name.size() > 3 &&
                             e.name.compare(e.name.size() - 3, 3, ".so") == 0;
            const std::size_t align = lib ? 16384 : 4;
            std::size_t base = local + 30 + e.name.size() + 6;
            std::size_t pad = (align - base % align) % align;
            put(extra, 0xd935, 2);
            put(extra, 2 + pad, 2);
            put(extra, align, 2);
            extra.append(pad, '\0');
        }
        put(z, kLocalSig, 4);
        put(z, e.version_needed, 2);
        put(z, flags, 2);
        put(z, e.method, 2);
        put(z, e.time, 2);
        put(z, e.date, 2);
        put(z, e.crc, 4);
        put(z, e.data.size(), 4);
        put(z, e.usize, 4);
        put(z, e.name.size(), 2);
        put(z, extra.size(), 2);
        z += e.name;
        z += extra;
        z += e.data;

        put(cd, kCentralSig, 4);
        put(cd, e.version_made, 2);
        put(cd, e.version_needed, 2);
        put(cd, flags, 2);
        put(cd, e.method, 2);
        put(cd, e.time, 2);
        put(cd, e.date, 2);
        put(cd, e.crc, 4);
        put(cd, e.data.size(), 4);
        put(cd, e.usize, 4);
        put(cd, e.name.size(), 2);
        put(cd, 0, 2);  // extra
        put(cd, 0, 2);  // comment
        put(cd, 0, 2);  // disk
        put(cd, e.internal_attr, 2);
        put(cd, e.external_attr, 4);
        put(cd, local, 4);
        cd += e.name;
    }
    cd_offset = z.size();
    z += cd;
    eocd_offset = z.size();
    put(z, kEndSig, 4);
    put(z, 0, 2);
    put(z, 0, 2);
    put(z, entries.size(), 2);
    put(z, entries.size(), 2);
    put(z, cd.size(), 4);
    put(z, cd_offset, 4);
    put(z, 0, 2);
    return z;
}

ZipEntry stored_entry(const std::string& name, const std::string& data) {
    ZipEntry e;
    e.name = name;
    e.method = 0;
    e.version_needed = 10;
    e.time = 0x0820;  // 01:01, 1981-01-01, the fixed date Android's tools use
    e.date = 0x0221;
    e.crc = crypto::crc32(data);
    e.usize = static_cast<std::uint32_t>(data.size());
    e.data = data;
    return e;
}

bool is_old_signature(const std::string& name) {
    if (name.rfind("META-INF/", 0) != 0 || name.find('/', 9) != std::string::npos) return false;
    if (name == "META-INF/MANIFEST.MF") return true;
    for (const char* ext : {".SF", ".RSA", ".DSA", ".EC"}) {
        std::size_t n = std::char_traits<char>::length(ext);
        if (name.size() > n && name.compare(name.size() - n, n, ext) == 0) return true;
    }
    return false;
}

// ---------------------------------------------------------------- inflate

// A small DEFLATE decoder (RFC 1951), after zlib's "puff": the manifest
// inside an APK is compressed, and it is the only entry that must be read.
class Inflater {
public:
    Inflater(const std::string& in, std::string& out) : in_(in), out_(out) {}

    bool run() {
        int last;
        do {
            last = bits(1);
            int type = bits(2);
            if (type == 0) stored();
            else if (type == 1) fixed();
            else if (type == 2) dynamic();
            else err_ = true;
        } while (!last && !err_);
        return !err_;
    }

private:
    struct Huffman {
        short count[16];
        short symbol[320];
    };

    int bits(int need) {
        std::uint32_t val = buf_;
        while (count_ < need) {
            if (pos_ >= in_.size()) {
                err_ = true;
                return 0;
            }
            val |= std::uint32_t(static_cast<unsigned char>(in_[pos_++])) << count_;
            count_ += 8;
        }
        buf_ = val >> need;
        count_ -= need;
        return static_cast<int>(val & ((1u << need) - 1));
    }

    int decode(const Huffman& h) {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; ++len) {
            code |= bits(1);
            int count = h.count[len];
            if (code - count < first) return h.symbol[index + (code - first)];
            index += count;
            first = (first + count) << 1;
            code <<= 1;
            if (err_) return -1;
        }
        err_ = true;
        return -1;
    }

    static int build(Huffman& h, const short* length, int n) {
        for (int len = 0; len < 16; ++len) h.count[len] = 0;
        for (int s = 0; s < n; ++s) h.count[length[s]]++;
        if (h.count[0] == n) return 0;
        int left = 1;
        for (int len = 1; len < 16; ++len) {
            left = (left << 1) - h.count[len];
            if (left < 0) return left;
        }
        short offs[16];
        offs[1] = 0;
        for (int len = 1; len < 15; ++len) offs[len + 1] = static_cast<short>(offs[len] + h.count[len]);
        for (int s = 0; s < n; ++s) {
            if (length[s]) h.symbol[offs[length[s]]++] = static_cast<short>(s);
        }
        return left;
    }

    void stored() {
        buf_ = 0;
        count_ = 0;
        if (pos_ + 4 > in_.size()) {
            err_ = true;
            return;
        }
        std::uint32_t len = rd(in_, pos_, 2), nlen = rd(in_, pos_ + 2, 2);
        pos_ += 4;
        if (len != (~nlen & 0xffff) || pos_ + len > in_.size()) {
            err_ = true;
            return;
        }
        out_.append(in_, pos_, len);
        pos_ += len;
    }

    void codes(const Huffman& lencode, const Huffman& distcode) {
        static const short lbase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const short lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static const short dbase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                        193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        static const short dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        while (!err_) {
            int sym = decode(lencode);
            if (sym < 0) return;
            if (sym < 256) {
                out_ += static_cast<char>(sym);
                continue;
            }
            if (sym == 256) return;
            sym -= 257;
            if (sym >= 29) {
                err_ = true;
                return;
            }
            std::size_t len = static_cast<std::size_t>(lbase[sym] + bits(lext[sym]));
            int dsym = decode(distcode);
            if (dsym < 0 || dsym >= 30) {
                err_ = true;
                return;
            }
            std::size_t dist = static_cast<std::size_t>(dbase[dsym] + bits(dext[dsym]));
            if (err_ || dist > out_.size()) {
                err_ = true;
                return;
            }
            for (std::size_t i = 0; i < len; ++i) out_ += out_[out_.size() - dist];
        }
    }

    void fixed() {
        Huffman lencode, distcode;
        short lengths[288];
        for (int s = 0; s < 288; ++s) lengths[s] = s < 144 ? 8 : s < 256 ? 9 : s < 280 ? 7 : 8;
        build(lencode, lengths, 288);
        for (int s = 0; s < 30; ++s) lengths[s] = 5;
        build(distcode, lengths, 30);
        codes(lencode, distcode);
    }

    void dynamic() {
        static const short order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        int nlen = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
        if (err_ || nlen > 286 || ndist > 30) {
            err_ = true;
            return;
        }
        short lengths[320] = {};
        for (int i = 0; i < ncode; ++i) lengths[order[i]] = static_cast<short>(bits(3));
        Huffman lencode, distcode;
        if (build(lencode, lengths, 19) != 0) {
            err_ = true;
            return;
        }
        int index = 0;
        while (index < nlen + ndist && !err_) {
            int sym = decode(lencode);
            if (sym < 0) return;
            if (sym < 16) {
                lengths[index++] = static_cast<short>(sym);
                continue;
            }
            short value = 0;
            int repeat;
            if (sym == 16) {
                if (index == 0) {
                    err_ = true;
                    return;
                }
                value = lengths[index - 1];
                repeat = 3 + bits(2);
            } else if (sym == 17) {
                repeat = 3 + bits(3);
            } else {
                repeat = 11 + bits(7);
            }
            if (index + repeat > nlen + ndist) {
                err_ = true;
                return;
            }
            while (repeat--) lengths[index++] = value;
        }
        if (err_ || lengths[256] == 0) {
            err_ = true;
            return;
        }
        int left = build(lencode, lengths, nlen);
        if (left < 0 || (left > 0 && nlen - lencode.count[0] != 1)) {
            err_ = true;
            return;
        }
        left = build(distcode, lengths + nlen, ndist);
        if (left < 0 || (left > 0 && ndist - distcode.count[0] != 1)) {
            err_ = true;
            return;
        }
        codes(lencode, distcode);
    }

    const std::string& in_;
    std::string& out_;
    std::size_t pos_ = 0;
    std::uint32_t buf_ = 0;
    int count_ = 0;
    bool err_ = false;
};

bool inflate(const std::string& in, std::uint32_t size, std::uint32_t crc, std::string& out) {
    out.clear();
    out.reserve(size);
    return Inflater(in, out).run() && out.size() == size && crypto::crc32(out) == crc;
}

// ---------------------------------------------------------------- binary XML

std::string utf16_to_utf8(const std::u16string& in) {
    std::string out;
    for (std::size_t i = 0; i < in.size(); ++i) {
        std::uint32_t c = in[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < in.size() && in[i + 1] >= 0xdc00 && in[i + 1] < 0xe000) {
            c = 0x10000 + ((c - 0xd800) << 10) + (in[++i] - 0xdc00);
        }
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xc0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xe0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else {
            out += static_cast<char>(0xf0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        }
    }
    return out;
}

std::u16string utf8_to_utf16(const std::string& in) {
    std::u16string out;
    for (std::size_t i = 0; i < in.size();) {
        unsigned char b = static_cast<unsigned char>(in[i]);
        std::uint32_t c;
        int extra;
        if (b < 0x80) {
            c = b;
            extra = 0;
        } else if ((b & 0xe0) == 0xc0) {
            c = b & 0x1f;
            extra = 1;
        } else if ((b & 0xf0) == 0xe0) {
            c = b & 0x0f;
            extra = 2;
        } else {
            c = b & 0x07;
            extra = 3;
        }
        ++i;
        for (int k = 0; k < extra && i < in.size(); ++k, ++i) c = (c << 6) | (static_cast<unsigned char>(in[i]) & 0x3f);
        if (c >= 0x10000) {
            c -= 0x10000;
            out += static_cast<char16_t>(0xd800 + (c >> 10));
            out += static_cast<char16_t>(0xdc00 + (c & 0x3ff));
        } else {
            out += static_cast<char16_t>(c);
        }
    }
    return out;
}

constexpr std::uint16_t kXmlType = 0x0003, kStringPoolType = 0x0001, kResourceMapType = 0x0180,
                        kStartElementType = 0x0102;
constexpr std::uint32_t kUtf8Flag = 1u << 8;
constexpr std::uint8_t kTypeString = 0x03, kTypeIntDec = 0x10, kTypeIntHex = 0x11;
constexpr std::uint32_t kNoString = 0xffffffffu;
constexpr std::uint32_t kAttrLabel = 0x01010001, kAttrName = 0x01010003, kAttrAuthorities = 0x01010018,
                        kAttrMinSdk = 0x0101020c, kAttrVersionCode = 0x0101021b, kAttrVersionName = 0x0101021c;

struct Manifest {
    std::string bytes;
    std::size_t pool_at = 0;
    bool utf8 = false;
    std::vector<std::string> strings;  // decoded, UTF-8
    std::vector<std::string> added;    // to append to the pool

    bool parse_pool(std::string& error) {
        if (bytes.size() < 8 || rd(bytes, 0, 2) != kXmlType) {
            error = "AndroidManifest.xml não está em XML binário";
            return false;
        }
        pool_at = rd(bytes, 2, 2);
        if (pool_at + 28 > bytes.size() || rd(bytes, pool_at, 2) != kStringPoolType) {
            error = "AndroidManifest.xml sem tabela de textos";
            return false;
        }
        const std::size_t p = pool_at;
        const std::uint32_t hs = rd(bytes, p + 2, 2), size = rd(bytes, p + 4, 4), count = rd(bytes, p + 8, 4);
        const std::uint32_t str_start = rd(bytes, p + 20, 4);
        utf8 = (rd(bytes, p + 16, 4) & kUtf8Flag) != 0;
        if (p + std::uint64_t(size) > bytes.size() || hs + 4ull * count > size) {
            error = "tabela de textos do manifesto corrompida";
            return false;
        }
        for (std::uint32_t i = 0; i < count; ++i) {
            std::size_t at = p + str_start + rd(bytes, p + hs + 4 * i, 4);
            if (at + 4 > p + size) {
                error = "tabela de textos do manifesto corrompida";
                return false;
            }
            if (utf8) {
                auto len = [&](std::size_t& a) {
                    std::uint32_t n = static_cast<unsigned char>(bytes[a++]);
                    if (n & 0x80) n = ((n & 0x7f) << 8) | static_cast<unsigned char>(bytes[a++]);
                    return n;
                };
                len(at);  // UTF-16 length
                std::uint32_t n = len(at);
                if (at + n > p + size) return false;
                strings.push_back(bytes.substr(at, n));
            } else {
                std::uint32_t n = rd(bytes, at, 2);
                at += 2;
                if (n & 0x8000) {
                    n = ((n & 0x7fff) << 16) | rd(bytes, at, 2);
                    at += 2;
                }
                if (at + 2ull * n > p + size) return false;
                std::u16string u;
                for (std::uint32_t k = 0; k < n; ++k) u += static_cast<char16_t>(rd(bytes, at + 2 * k, 2));
                strings.push_back(utf16_to_utf8(u));
            }
        }
        return true;
    }

    // Index of a new string in the pool (added at the end when written).
    std::uint32_t intern(const std::string& s) {
        for (std::size_t i = 0; i < added.size(); ++i) {
            if (added[i] == s) return static_cast<std::uint32_t>(strings.size() + i);
        }
        added.push_back(s);
        return static_cast<std::uint32_t>(strings.size() + added.size() - 1);
    }

    std::string str(std::uint32_t i) const { return i < strings.size() ? strings[i] : std::string(); }

    // The file with the new strings appended to the pool.
    std::string rebuild() const {
        const std::size_t p = pool_at;
        const std::uint32_t hs = rd(bytes, p + 2, 2), size = rd(bytes, p + 4, 4), count = rd(bytes, p + 8, 4);
        const std::uint32_t styles = rd(bytes, p + 12, 4), str_start = rd(bytes, p + 20, 4),
                            style_start = rd(bytes, p + 24, 4);
        const std::uint32_t str_end = styles ? style_start : size;
        std::string offsets = bytes.substr(p + hs, 4ull * count);
        std::string style_offsets = bytes.substr(p + hs + 4ull * count, 4ull * styles);
        std::string data = bytes.substr(p + str_start, str_end - str_start);
        for (const auto& s : added) {
            put(offsets, data.size(), 4);
            if (utf8) {
                auto len = [&](std::size_t n) {
                    if (n > 0x7f) data += static_cast<char>(0x80 | (n >> 8));
                    data += static_cast<char>(n & 0xff);
                };
                len(utf8_to_utf16(s).size());
                len(s.size());
                data += s;
                data += '\0';
            } else {
                std::u16string u = utf8_to_utf16(s);
                if (u.size() > 0x7fff) {
                    put(data, 0x8000 | (u.size() >> 16), 2);
                    put(data, u.size() & 0xffff, 2);
                } else {
                    put(data, u.size(), 2);
                }
                for (char16_t c : u) put(data, c, 2);
                put(data, 0, 2);
            }
        }
        while (data.size() % 4) data += '\0';
        std::string style_data = styles ? bytes.substr(p + style_start, size - style_start) : std::string();

        std::string pool = bytes.substr(p, hs);
        const std::uint32_t new_str_start = hs + static_cast<std::uint32_t>(offsets.size() + style_offsets.size());
        pool += offsets + style_offsets + data + style_data;
        wr(pool, 4, static_cast<std::uint32_t>(pool.size()), 4);
        wr(pool, 8, count + static_cast<std::uint32_t>(added.size()), 4);
        wr(pool, 20, new_str_start, 4);
        wr(pool, 24, styles ? new_str_start + static_cast<std::uint32_t>(data.size()) : 0, 4);

        std::string out = bytes.substr(0, p) + pool + bytes.substr(p + size);
        wr(out, 4, static_cast<std::uint32_t>(out.size()), 4);
        return out;
    }
};

struct ManifestInfo {
    std::string package;
    long version_code = 0;
    std::string version_name;
    int min_sdk = 1;
};

bool patch_manifest(const std::string& in, const ApkRequest& req, std::string& out, ManifestInfo& info,
                    std::string& error) {
    Manifest m;
    m.bytes = in;
    if (!m.parse_pool(error)) {
        if (error.empty()) error = "tabela de textos do manifesto corrompida";
        return false;
    }
    std::string& b = m.bytes;
    std::vector<std::uint32_t> res_ids;
    bool found_package = false, found_label = false;
    const std::uint32_t pkg_idx = m.intern(req.package), label_idx = m.intern(req.label);

    auto set_string = [&](std::size_t attr, std::uint32_t idx) {
        wr(b, attr + 8, idx, 4);
        wr(b, attr + 12, 8, 2);
        b[attr + 14] = 0;
        b[attr + 15] = static_cast<char>(kTypeString);
        wr(b, attr + 16, idx, 4);
    };

    // First pass: the old package, needed to rename what depends on it.
    for (int pass = 0; pass < 2; ++pass) {
        std::size_t at = rd(b, 2, 2);
        while (at + 8 <= b.size()) {
            const std::uint32_t type = rd(b, at, 2), hs = rd(b, at + 2, 2), size = rd(b, at + 4, 4);
            if (size < 8 || at + size > b.size()) {
                error = "AndroidManifest.xml corrompido";
                return false;
            }
            if (type == kResourceMapType && pass == 0) {
                for (std::size_t i = at + hs; i + 4 <= at + size; i += 4) res_ids.push_back(rd(b, i, 4));
            } else if (type == kStartElementType) {
                const std::size_t ext = at + hs;
                const std::string element = m.str(rd(b, ext + 4, 4));
                const std::uint32_t attr_start = rd(b, ext + 8, 2), attr_size = rd(b, ext + 10, 2),
                                    attr_count = rd(b, ext + 12, 2);
                for (std::uint32_t i = 0; i < attr_count; ++i) {
                    const std::size_t attr = ext + attr_start + std::size_t(i) * attr_size;
                    if (attr + 20 > at + size) {
                        error = "AndroidManifest.xml corrompido";
                        return false;
                    }
                    const std::uint32_t name = rd(b, attr + 4, 4), raw = rd(b, attr + 8, 4);
                    const std::uint8_t data_type = static_cast<std::uint8_t>(b[attr + 15]);
                    const std::uint32_t data = rd(b, attr + 16, 4);
                    const std::uint32_t id = name < res_ids.size() ? res_ids[name] : 0;
                    const std::string raw_text = raw == kNoString ? std::string() : m.str(raw);
                    if (pass == 0) {
                        if (element == "manifest" && id == 0 && m.str(name) == "package") info.package = raw_text;
                        continue;
                    }
                    if (element == "manifest" && id == 0 && m.str(name) == "package") {
                        set_string(attr, pkg_idx);
                        found_package = true;
                    } else if (element == "manifest" && id == kAttrVersionCode) {
                        info.version_code = static_cast<std::int32_t>(data);
                        if (req.version_code >= 0) {
                            wr(b, attr + 8, kNoString, 4);
                            b[attr + 15] = static_cast<char>(kTypeIntDec);
                            wr(b, attr + 16, static_cast<std::uint32_t>(req.version_code), 4);
                            info.version_code = req.version_code;
                        }
                    } else if (element == "manifest" && id == kAttrVersionName) {
                        info.version_name = raw_text;
                        if (!req.version_name.empty()) {
                            set_string(attr, m.intern(req.version_name));
                            info.version_name = req.version_name;
                        }
                    } else if (element == "uses-sdk" && id == kAttrMinSdk) {
                        if (data_type == kTypeIntDec || data_type == kTypeIntHex) {
                            info.min_sdk = static_cast<int>(data);
                        } else {
                            error = "o runtime pede uma versão de testes do Android (minSdk " + raw_text + ")";
                            return false;
                        }
                    } else if (element == "application" && id == kAttrLabel) {
                        set_string(attr, label_idx);
                        found_label = true;
                    } else if (id == kAttrName && !raw_text.empty() && raw_text[0] == '.' &&
                               (element == "application" || element == "activity" || element == "activity-alias" ||
                                element == "service" || element == "receiver" || element == "provider")) {
                        // A class relative to the old package keeps pointing at it.
                        set_string(attr, m.intern(info.package + raw_text));
                    } else if (!info.package.empty() &&
                               ((id == kAttrName && (element == "permission" || element == "uses-permission")) ||
                                id == kAttrAuthorities) &&
                               raw_text.rfind(info.package + ".", 0) == 0) {
                        // Permissions and providers named after the package
                        // would clash between two games.
                        set_string(attr, m.intern(req.package + raw_text.substr(info.package.size())));
                    }
                }
            }
            at += size;
        }
    }
    if (!found_package) {
        error = "AndroidManifest.xml sem package";
        return false;
    }
    if (!found_label) {
        error = "AndroidManifest.xml sem android:label no <application>";
        return false;
    }
    out = m.rebuild();
    return true;
}

// ---------------------------------------------------------------- signing

constexpr std::uint32_t kV2BlockId = 0x7109871a;
constexpr std::uint32_t kRsaPkcs1Sha256 = 0x0103;

// Digest of the APK's contents as APK Signature Scheme v2 defines it: the
// entries, the central directory and the end record, in 1 MiB chunks.
std::string content_digest(const std::string& z, std::size_t cd, std::size_t eocd) {
    constexpr std::size_t kChunk = 1 << 20;
    std::string chunks;
    std::uint32_t count = 0;
    const std::pair<std::size_t, std::size_t> sections[] = {{0, cd}, {cd, eocd}, {eocd, z.size()}};
    for (const auto& [begin, end] : sections) {
        for (std::size_t at = begin; at < end; at += kChunk) {
            std::size_t n = std::min(kChunk, end - at);
            std::string head(1, '\xa5');
            put(head, n, 4);
            crypto::Sha256 h;
            h.update(head);
            h.update(z.data() + at, n);
            chunks += h.finish();
            ++count;
        }
    }
    std::string head(1, '\x5a');
    put(head, count, 4);
    return crypto::sha256(head + chunks);
}

bool sign_v2(const std::string& z, std::size_t cd, std::size_t eocd, const crypto::SigningKey& key, std::string& out,
             std::string& error) {
    std::string alg;
    put(alg, kRsaPkcs1Sha256, 4);
    const std::string digests = lp(lp(alg + lp(content_digest(z, cd, eocd))));
    const std::string signed_data = digests + lp(lp(key.certificate)) + lp("");
    const std::string signature = crypto::rsa_sign_sha256(key.key, signed_data);
    if (signature.empty() || !crypto::rsa_verify_sha256(key.key.n, key.key.e, signed_data, signature)) {
        error = "a chave de assinatura não funciona (arquivo da chave corrompido?)";
        return false;
    }
    const std::string signer =
        lp(signed_data) + lp(lp(alg + lp(signature))) + lp(crypto::rsa_public_key_info(key.key));
    const std::string value = lp(lp(signer));

    std::string pair;
    put(pair, value.size() + 4, 8);
    put(pair, kV2BlockId, 4);
    pair += value;
    std::string block;
    const std::uint64_t size = pair.size() + 8 + 16;
    put(block, size, 8);
    block += pair;
    put(block, size, 8);
    block += "APK Sig Block 42";

    out = z.substr(0, cd) + block + z.substr(cd);
    wr(out, eocd + block.size() + 16, static_cast<std::uint32_t>(cd + block.size()), 4);
    return true;
}

} // namespace

bool looks_like_apk(const std::string& bytes) {
    if (bytes.size() < 4 || rd(bytes, 0, 4) != kLocalSig) return false;
    std::vector<ZipEntry> entries;
    std::string error;
    if (!read_zip(bytes, entries, error)) return false;
    for (const auto& e : entries) {
        if (e.name == "AndroidManifest.xml") return true;
    }
    return false;
}

bool apk_can_run_games(const std::string& apk) {
    std::vector<ZipEntry> entries;
    std::string error;
    if (!read_zip(apk, entries, error)) return false;
    for (const auto& e : entries) {
        if (e.name == kApkRuntimeMarker) return true;
    }
    return false;
}

std::string default_android_package(const std::string& name) {
    // Accented Latin letters (U+00C0..U+00FF) lose the accent; other
    // characters become '_'.
    static const char kLatin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo_ouuuuyty";
    std::string part;
    for (std::size_t i = 0; i < name.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (c == 0xc3 && i + 1 < name.size()) {
            unsigned char next = static_cast<unsigned char>(name[i + 1]);
            if (next >= 0x80 && next <= 0xbf) {
                c = static_cast<unsigned char>(kLatin1[next - 0x80]);
                ++i;
            }
        }
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c - 'A' + 'a');
        bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (ok) part += static_cast<char>(c);
        else if (!part.empty() && part.back() != '_') part += '_';
        if (c >= 0x80) {
            while (i + 1 < name.size() && (static_cast<unsigned char>(name[i + 1]) & 0xc0) == 0x80) ++i;
        }
    }
    while (!part.empty() && part.back() == '_') part.pop_back();
    if (part.empty() || !(part[0] >= 'a' && part[0] <= 'z')) part = "jogo" + std::string(part.empty() ? "" : "_") + part;
    return "io.github.mindstone.game." + part;
}

bool valid_android_package(const std::string& package) {
    int parts = 0;
    std::size_t start = 0;
    while (true) {
        std::size_t dot = package.find('.', start);
        std::string part = package.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (part.empty()) return false;
        char first = part[0];
        if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'))) return false;
        for (char c : part) {
            bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
            if (!ok) return false;
        }
        ++parts;
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return parts >= 2;
}

bool make_apk(const ApkRequest& req, ApkResult& out, std::string& error) {
    std::vector<ZipEntry> entries;
    if (!read_zip(req.runtime, entries, error)) return false;
    std::vector<ZipEntry> kept;
    ManifestInfo info;
    bool have_manifest = false;
    for (auto& e : entries) {
        if (is_old_signature(e.name) || e.name == "assets/game.msb") continue;
        if (e.name == "AndroidManifest.xml") have_manifest = true;
        kept.push_back(std::move(e));
    }
    if (!have_manifest) {
        error = "o APK não tem AndroidManifest.xml";
        return false;
    }
    for (auto& e : kept) {
        if (e.name != "AndroidManifest.xml") continue;
        std::string xml;
        if (e.method == 0) {
            xml = e.data;
        } else if (e.method == 8) {
            if (!inflate(e.data, e.usize, e.crc, xml)) {
                error = "não foi possível descomprimir o AndroidManifest.xml";
                return false;
            }
        } else {
            error = "AndroidManifest.xml com compressão desconhecida";
            return false;
        }
        std::string patched;
        if (!patch_manifest(xml, req, patched, info, error)) return false;
        e = stored_entry(e.name, patched);
    }
    if (info.min_sdk < 24) {
        error = "o runtime aceita Android antigo (minSdk " + std::to_string(info.min_sdk) +
                "); a assinatura v2 do mindstone precisa de minSdk 24 ou mais";
        return false;
    }
    kept.push_back(stored_entry("assets/game.msb", req.game));

    std::size_t cd = 0, eocd = 0;
    std::string zip = write_zip(kept, cd, eocd);
    if (!sign_v2(zip, cd, eocd, req.key, out.apk, error)) return false;
    out.version_code = info.version_code;
    out.version_name = info.version_name;
    out.min_sdk = info.min_sdk;
    return true;
}

} // namespace stone
