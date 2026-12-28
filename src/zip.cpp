#include "stone/zip.hpp"

#include "stone/crypto.hpp"

namespace stone::zip {

namespace {

std::uint32_t rd(const std::string& s, std::size_t at, int n) {
    std::uint32_t v = 0;
    for (int i = 0; i < n; ++i) v |= std::uint32_t(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

// A small DEFLATE decoder (RFC 1951), after zlib's "puff": used for the
// manifest inside an APK and for packages.
class Inflater {
public:
    Inflater(const std::string& in, std::string& out, std::size_t limit) : in_(in), out_(out), limit_(limit) {}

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
            if (out_.size() > limit_) {
                err_ = true;
                return;
            }
            sym -= 257;
            if (sym >= 29) {
                err_ = true;
                return;
            }
            std::size_t len = static_cast<std::size_t>(lbase[sym]) + static_cast<std::size_t>(bits(lext[sym]));
            int dsym = decode(distcode);
            if (dsym < 0 || dsym >= 30) {
                err_ = true;
                return;
            }
            std::size_t dist = static_cast<std::size_t>(dbase[dsym]) + static_cast<std::size_t>(bits(dext[dsym]));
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
    std::size_t limit_;  // a small file must not fill the memory
    std::size_t pos_ = 0;
    std::uint32_t buf_ = 0;
    int count_ = 0;
    bool err_ = false;
};

} // namespace

bool inflate(const std::string& in, std::uint32_t size, std::uint32_t crc, std::string& out) {
    return inflate(in, size, out) && crypto::crc32(out) == crc;
}

bool inflate(const std::string& in, std::uint32_t size, std::string& out) {
    out.clear();
    out.reserve(size);
    return Inflater(in, out, size).run() && out.size() == size;
}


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
        error = "não é um arquivo ZIP";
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
            error = "o ZIP tem arquivos criptografados";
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


bool extract(const ZipEntry& e, std::string& out, std::string& error) {
    if (e.method == 0) {
        if (crypto::crc32(e.data) != e.crc) {
            error = "CRC errado em " + e.name;
            return false;
        }
        out = e.data;
        return true;
    }
    if (e.method != 8) {
        error = "compressão não suportada em " + e.name + " (só stored e deflate)";
        return false;
    }
    if (!inflate(e.data, e.usize, e.crc, out)) {
        error = "não foi possível descompactar " + e.name;
        return false;
    }
    return true;
}

} // namespace stone::zip
