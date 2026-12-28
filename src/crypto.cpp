#include "stone/crypto.hpp"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <fstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#endif

namespace stone::crypto {

// ---------------------------------------------------------------- SHA-256

namespace {

constexpr std::uint32_t kK[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

inline std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

} // namespace

Sha256::Sha256()
    : h_{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19} {}

void Sha256::block(const unsigned char* p) {
    std::uint32_t w[64];
    for (std::size_t i = 0; i < 16; ++i) {
        w[i] = (std::uint32_t(p[4 * i]) << 24) | (std::uint32_t(p[4 * i + 1]) << 16) |
               (std::uint32_t(p[4 * i + 2]) << 8) | std::uint32_t(p[4 * i + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
    for (int i = 0; i < 64; ++i) {
        std::uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + kK[i] + w[i];
        std::uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h_[0] += a;
    h_[1] += b;
    h_[2] += c;
    h_[3] += d;
    h_[4] += e;
    h_[5] += f;
    h_[6] += g;
    h_[7] += h;
}

void Sha256::update(const void* data, std::size_t size) {
    const auto* p = static_cast<const unsigned char*>(data);
    total_ += size;
    while (size > 0) {
        if (used_ == 0 && size >= 64) {
            block(p);
            p += 64;
            size -= 64;
            continue;
        }
        std::size_t n = std::min(size, 64 - used_);
        std::memcpy(buf_ + used_, p, n);
        used_ += n;
        p += n;
        size -= n;
        if (used_ == 64) {
            block(buf_);
            used_ = 0;
        }
    }
}

std::string Sha256::finish() {
    std::uint64_t bits = total_ * 8;
    unsigned char pad = 0x80;
    update(&pad, 1);
    unsigned char zero = 0;
    while (used_ != 56) update(&zero, 1);
    unsigned char len[8];
    for (int i = 0; i < 8; ++i) len[i] = static_cast<unsigned char>(bits >> (56 - 8 * i));
    update(len, 8);
    std::string out(32, '\0');
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 4; ++j) out[4 * i + j] = static_cast<char>(h_[i] >> (24 - 8 * j));
    }
    return out;
}

std::string sha256(const std::string& data) {
    Sha256 h;
    h.update(data);
    return h.finish();
}

std::uint32_t crc32(const std::string& data) {
    static const std::vector<std::uint32_t> table = [] {
        std::vector<std::uint32_t> t(256);
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xffffffffu;
    for (unsigned char b : data) c = table[(c ^ b) & 0xff] ^ (c >> 8);
    return c ^ 0xffffffffu;
}

bool random_bytes(void* out, std::size_t size) {
#ifdef _WIN32
    return BCryptGenRandom(nullptr, static_cast<PUCHAR>(out), static_cast<ULONG>(size),
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
    std::ifstream in("/dev/urandom", std::ios::binary);
    return in && in.read(static_cast<char*>(out), static_cast<std::streamsize>(size));
#endif
}

// ---------------------------------------------------------------- base64

namespace {
constexpr char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

std::string base64_encode(const std::string& data) {
    std::string out;
    std::size_t i = 0;
    for (; i + 2 < data.size(); i += 3) {
        std::uint32_t v = (std::uint32_t(static_cast<unsigned char>(data[i])) << 16) |
                          (std::uint32_t(static_cast<unsigned char>(data[i + 1])) << 8) |
                          std::uint32_t(static_cast<unsigned char>(data[i + 2]));
        for (int k = 3; k >= 0; --k) out += kB64[(v >> (6 * k)) & 63];
    }
    if (i < data.size()) {
        std::uint32_t v = std::uint32_t(static_cast<unsigned char>(data[i])) << 16;
        if (i + 1 < data.size()) v |= std::uint32_t(static_cast<unsigned char>(data[i + 1])) << 8;
        out += kB64[(v >> 18) & 63];
        out += kB64[(v >> 12) & 63];
        out += i + 1 < data.size() ? kB64[(v >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

bool base64_decode(const std::string& text, std::string& out) {
    out.clear();
    std::uint32_t acc = 0;
    int bits = 0;
    bool ended = false;
    for (char c : text) {
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
        if (c == '=') {
            ended = true;
            continue;
        }
        const char* p = std::strchr(kB64, c);
        if (!p || c == '\0' || ended) return false;
        acc = (acc << 6) | static_cast<std::uint32_t>(p - kB64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += static_cast<char>((acc >> bits) & 0xff);
        }
    }
    return true;
}

// ---------------------------------------------------------------- big numbers

namespace {

// Unsigned, 32-bit limbs, least significant first, no leading zero limbs.
using Num = std::vector<std::uint32_t>;

void trim(Num& a) {
    while (!a.empty() && a.back() == 0) a.pop_back();
}

Num from_bytes(const std::string& be) {
    Num r((be.size() + 3) / 4, 0);
    for (std::size_t i = 0; i < be.size(); ++i) {
        std::size_t pos = be.size() - 1 - i;
        r[pos / 4] |= std::uint32_t(static_cast<unsigned char>(be[i])) << (8 * (pos % 4));
    }
    trim(r);
    return r;
}

// Big-endian bytes, left-padded with zeros to `len` (0: as short as possible).
std::string to_bytes(const Num& a, std::size_t len = 0) {
    std::string s;
    for (std::size_t i = a.size() * 4; i-- > 0;) s += static_cast<char>((a[i / 4] >> (8 * (i % 4))) & 0xff);
    std::size_t first = s.find_first_not_of('\0');
    s = first == std::string::npos ? std::string() : s.substr(first);
    if (s.size() < len) s.insert(0, len - s.size(), '\0');
    return s;
}

std::size_t bit_length(const Num& a) {
    if (a.empty()) return 0;
    std::size_t n = 32 * (a.size() - 1);
    for (std::uint32_t top = a.back(); top; top >>= 1) ++n;
    return n;
}

bool bit(const Num& a, std::size_t i) { return i / 32 < a.size() && ((a[i / 32] >> (i % 32)) & 1); }

int cmp(const Num& a, const Num& b) {
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    for (std::size_t i = a.size(); i-- > 0;) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

Num add(const Num& a, const Num& b) {
    Num r(std::max(a.size(), b.size()) + 1, 0);
    std::uint64_t carry = 0;
    for (std::size_t i = 0; i < r.size(); ++i) {
        std::uint64_t s = carry;
        if (i < a.size()) s += a[i];
        if (i < b.size()) s += b[i];
        r[i] = static_cast<std::uint32_t>(s);
        carry = s >> 32;
    }
    trim(r);
    return r;
}

// a -= b, with a >= b.
void sub_in_place(Num& a, const Num& b) {
    std::int64_t borrow = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        std::int64_t d = std::int64_t(a[i]) - borrow - (i < b.size() ? std::int64_t(b[i]) : 0);
        borrow = d < 0;
        a[i] = static_cast<std::uint32_t>(d + (borrow << 32));
    }
    trim(a);
}

Num sub(Num a, const Num& b) {
    sub_in_place(a, b);
    return a;
}

Num mul(const Num& a, const Num& b) {
    if (a.empty() || b.empty()) return {};
    Num r(a.size() + b.size(), 0);
    for (std::size_t i = 0; i < a.size(); ++i) {
        std::uint64_t carry = 0;
        for (std::size_t j = 0; j < b.size(); ++j) {
            std::uint64_t t = std::uint64_t(a[i]) * b[j] + r[i + j] + carry;
            r[i + j] = static_cast<std::uint32_t>(t);
            carry = t >> 32;
        }
        r[i + b.size()] = static_cast<std::uint32_t>(carry);
    }
    trim(r);
    return r;
}

Num shift_left(const Num& a, std::size_t n) {
    if (a.empty()) return {};
    Num r(a.size() + n / 32 + 1, 0);
    std::size_t limbs = n / 32, bits = n % 32;
    for (std::size_t i = 0; i < a.size(); ++i) {
        r[i + limbs] |= a[i] << bits;
        if (bits) r[i + limbs + 1] |= a[i] >> (32 - bits);
    }
    trim(r);
    return r;
}

Num shift_right(const Num& a, std::size_t n) {
    std::size_t limbs = n / 32, bits = n % 32;
    if (limbs >= a.size()) return {};
    Num r(a.size() - limbs, 0);
    for (std::size_t i = 0; i < r.size(); ++i) {
        r[i] = a[i + limbs] >> bits;
        if (bits && i + limbs + 1 < a.size()) r[i] |= a[i + limbs + 1] << (32 - bits);
    }
    trim(r);
    return r;
}

// Shift-and-subtract division: slow per bit, but only the quotient's bits
// are walked, and the expensive work (exponentiation) needs no division.
void divmod(const Num& a, const Num& b, Num& q, Num& r) {
    r = a;
    q.clear();
    if (cmp(a, b) < 0) return;
    std::size_t k = bit_length(a) - bit_length(b);
    Num d = shift_left(b, k);
    q.assign(k / 32 + 1, 0);
    for (std::size_t i = k + 1; i-- > 0;) {
        if (cmp(r, d) >= 0) {
            sub_in_place(r, d);
            q[i / 32] |= 1u << (i % 32);
        }
        d = shift_right(d, 1);
    }
    trim(q);
}

Num mod(const Num& a, const Num& m) {
    Num q, r;
    divmod(a, m, q, r);
    return r;
}

std::uint32_t mod_small(const Num& a, std::uint32_t m) {
    std::uint64_t r = 0;
    for (std::size_t i = a.size(); i-- > 0;) r = ((r << 32) | a[i]) % m;
    return static_cast<std::uint32_t>(r);
}

// Montgomery arithmetic modulo an odd n.
class Mont {
public:
    explicit Mont(const Num& n) : n_(n), k_(n.size()) {
        std::uint32_t inv = 1;  // n^-1 mod 2^32 by Newton's iteration
        for (int i = 0; i < 5; ++i) inv *= 2 - n[0] * inv;
        ninv_ = ~inv + 1;
        Num big(2 * k_ + 1, 0);
        big[2 * k_] = 1;
        r2_ = pad(mod(big, n_));
        one_ = pad(Num{1});
    }

    // base^exp mod n.
    Num pow(const Num& base, const Num& exp) const {
        Num x = mul(pad(mod(base, n_)), r2_);
        Num acc = mul(one_, r2_);
        for (std::size_t i = bit_length(exp); i-- > 0;) {
            acc = mul(acc, acc);
            if (bit(exp, i)) acc = mul(acc, x);
        }
        Num r = mul(acc, one_);
        trim(r);
        return r;
    }

private:
    Num pad(Num a) const {
        a.resize(k_, 0);
        return a;
    }

    // a * b / R mod n, both padded to k limbs (CIOS).
    Num mul(const Num& a, const Num& b) const {
        std::vector<std::uint32_t> t(k_ + 2, 0);
        for (std::size_t i = 0; i < k_; ++i) {
            std::uint64_t c = 0;
            for (std::size_t j = 0; j < k_; ++j) {
                std::uint64_t s = std::uint64_t(t[j]) + std::uint64_t(a[j]) * b[i] + c;
                t[j] = static_cast<std::uint32_t>(s);
                c = s >> 32;
            }
            std::uint64_t s = std::uint64_t(t[k_]) + c;
            t[k_] = static_cast<std::uint32_t>(s);
            t[k_ + 1] = static_cast<std::uint32_t>(s >> 32);
            std::uint32_t m = t[0] * ninv_;
            s = std::uint64_t(t[0]) + std::uint64_t(m) * n_[0];
            c = s >> 32;
            for (std::size_t j = 1; j < k_; ++j) {
                s = std::uint64_t(t[j]) + std::uint64_t(m) * n_[j] + c;
                t[j - 1] = static_cast<std::uint32_t>(s);
                c = s >> 32;
            }
            s = std::uint64_t(t[k_]) + c;
            t[k_ - 1] = static_cast<std::uint32_t>(s);
            t[k_] = t[k_ + 1] + static_cast<std::uint32_t>(s >> 32);
        }
        Num r(t.begin(), t.begin() + static_cast<std::ptrdiff_t>(k_ + 1));
        trim(r);
        if (cmp(r, n_) >= 0) sub_in_place(r, n_);
        return pad(r);
    }

    Num n_;
    std::size_t k_;
    std::uint32_t ninv_;
    Num r2_, one_;
};

// a^-1 mod m, or empty if there is none.
Num mod_inverse(const Num& a, const Num& m) {
    struct Signed {
        Num mag;
        bool neg = false;
    };
    auto minus = [](const Signed& x, const Signed& y) {  // x - y
        if (x.neg != y.neg) return Signed{add(x.mag, y.mag), x.neg};
        if (cmp(x.mag, y.mag) >= 0) return Signed{sub(x.mag, y.mag), x.neg};
        return Signed{sub(y.mag, x.mag), !x.neg};
    };
    Num r0 = m, r1 = mod(a, m);
    Signed s0{{}, false}, s1{{1}, false};
    while (!r1.empty()) {
        Num q, rem;
        divmod(r0, r1, q, rem);
        r0 = r1;
        r1 = rem;
        Signed s = minus(s0, Signed{mul(q, s1.mag), s1.neg});
        s0 = s1;
        s1 = s;
    }
    if (cmp(r0, Num{1}) != 0) return {};
    Num v = mod(s0.mag, m);
    if (s0.neg && !v.empty()) v = sub(m, v);
    return v;
}

Num random_below(const Num& limit) {  // uniform enough in [0, limit)
    std::string bytes((bit_length(limit) + 7) / 8 + 8, '\0');
    random_bytes(&bytes[0], bytes.size());
    return mod(from_bytes(bytes), limit);
}

const std::vector<std::uint32_t>& small_primes() {
    static const std::vector<std::uint32_t> primes = [] {
        std::vector<std::uint32_t> out;
        std::vector<bool> composite(4000, false);
        for (std::uint32_t i = 3; i < composite.size(); i += 2) {
            if (composite[i]) continue;
            out.push_back(i);
            for (std::uint32_t j = i * i; j < composite.size(); j += 2 * i) composite[j] = true;
        }
        return out;
    }();
    return primes;
}

bool probably_prime(const Num& n, int rounds) {
    const Num one{1};
    Num n1 = sub(n, one);
    std::size_t s = 0;
    while (!bit(n1, s)) ++s;
    Num d = shift_right(n1, s);
    Mont mont(n);
    for (int r = 0; r < rounds; ++r) {
        Num a = r == 0 ? Num{2} : add(random_below(sub(n, Num{3})), Num{2});
        Num x = mont.pow(a, d);
        if (cmp(x, one) == 0 || cmp(x, n1) == 0) continue;
        bool witness = true;
        for (std::size_t i = 1; i < s && witness; ++i) {
            x = mont.pow(x, Num{2});
            if (cmp(x, n1) == 0) witness = false;
        }
        if (witness) return false;
    }
    return true;
}

bool random_prime(std::size_t bits, Num& out) {
    std::string bytes(bits / 8, '\0');
    for (int attempt = 0; attempt < 100000; ++attempt) {
        if (!random_bytes(&bytes[0], bytes.size())) return false;
        bytes[0] = static_cast<char>(bytes[0] | 0xc0);  // so p*q has exactly 2*bits bits
        bytes.back() = static_cast<char>(bytes.back() | 1);
        Num n = from_bytes(bytes);
        bool divisible = false;
        for (std::uint32_t p : small_primes()) {
            if (mod_small(n, p) == 0) {
                divisible = true;
                break;
            }
        }
        if (divisible || mod_small(n, 65537) == 1) continue;  // e must not divide p-1
        if (probably_prime(n, 8)) {
            out = n;
            return true;
        }
    }
    return false;
}

// DigestInfo for SHA-256, before the hash (RFC 8017, 9.2).
const std::string kSha256DigestInfo("\x30\x31\x30\x0d\x06\x09\x60\x86\x48\x01\x65\x03\x04\x02\x01\x05\x00\x04\x20", 19);

std::string pkcs1_encoded(const std::string& message, std::size_t k) {
    std::string t = kSha256DigestInfo + sha256(message);
    if (k < t.size() + 11) return "";
    return std::string("\x00\x01", 2) + std::string(k - t.size() - 3, '\xff') + std::string(1, '\0') + t;
}

// ---------------------------------------------------------------- DER

std::string der_length(std::size_t n) {
    if (n < 0x80) return std::string(1, static_cast<char>(n));
    std::string bytes;
    for (; n; n >>= 8) bytes.insert(bytes.begin(), static_cast<char>(n & 0xff));
    return static_cast<char>(0x80 | bytes.size()) + bytes;
}

std::string tlv(unsigned char tag, const std::string& content) {
    return static_cast<char>(tag) + der_length(content.size()) + content;
}

std::string seq(const std::string& content) { return tlv(0x30, content); }

std::string der_uint(const std::string& be) {
    std::size_t first = be.find_first_not_of('\0');
    std::string v = first == std::string::npos ? std::string(1, '\0') : be.substr(first);
    if (static_cast<unsigned char>(v[0]) & 0x80) v.insert(v.begin(), '\0');
    return tlv(0x02, v);
}

const std::string kOidRsa("\x06\x09\x2a\x86\x48\x86\xf7\x0d\x01\x01\x01", 11);
const std::string kOidSha256Rsa("\x06\x09\x2a\x86\x48\x86\xf7\x0d\x01\x01\x0b", 11);
const std::string kOidCommonName("\x06\x03\x55\x04\x03", 5);
const std::string kDerNull("\x05\x00", 2);

struct DerReader {
    const std::string& s;
    std::size_t pos = 0;
    std::size_t end;

    DerReader(const std::string& data) : s(data), end(data.size()) {}

    bool next(unsigned char& tag, std::string& content) {
        if (pos + 2 > end) return false;
        tag = static_cast<unsigned char>(s[pos++]);
        std::size_t len = static_cast<unsigned char>(s[pos++]);
        if (len & 0x80) {
            std::size_t count = len & 0x7f;
            if (count == 0 || count > 4 || pos + count > end) return false;
            len = 0;
            for (std::size_t i = 0; i < count; ++i) len = (len << 8) | static_cast<unsigned char>(s[pos++]);
        }
        if (len > end - pos) return false;
        content = s.substr(pos, len);
        pos += len;
        return true;
    }

    bool expect(unsigned char want, std::string& content) {
        unsigned char tag = 0;
        return next(tag, content) && tag == want;
    }

    bool uint(std::string& out) {
        if (!expect(0x02, out) || out.empty()) return false;
        std::size_t first = out.find_first_not_of('\0');
        out = first == std::string::npos ? std::string() : out.substr(first);
        return true;
    }
};

bool parse_pkcs1(const std::string& der, RsaKey& key) {
    DerReader outer(der);
    std::string body;
    if (!outer.expect(0x30, body)) return false;
    DerReader r(body);
    std::string version;
    return r.uint(version) && r.uint(key.n) && r.uint(key.e) && r.uint(key.d) && r.uint(key.p) && r.uint(key.q) &&
           r.uint(key.dp) && r.uint(key.dq) && r.uint(key.qinv) && !key.n.empty() && !key.d.empty();
}

bool parse_pkcs8(const std::string& der, RsaKey& key, std::string& error) {
    DerReader outer(der);
    std::string body, version, alg, priv;
    if (!outer.expect(0x30, body)) return false;
    DerReader r(body);
    if (!r.uint(version) || !r.expect(0x30, alg)) return false;
    if (alg.compare(0, kOidRsa.size(), kOidRsa) != 0) {
        error = "a chave não é RSA; só chaves RSA servem para assinar o APK";
        return false;
    }
    return r.expect(0x04, priv) && parse_pkcs1(priv, key);
}

std::string pem_block(const std::string& type, const std::string& der) {
    std::string b64 = base64_encode(der), out = "-----BEGIN " + type + "-----\n";
    for (std::size_t i = 0; i < b64.size(); i += 64) out += b64.substr(i, 64) + "\n";
    return out + "-----END " + type + "-----\n";
}

std::string der_time(const std::tm& t, int year) {
    char buf[32];
    if (year >= 1950 && year < 2050) {
        std::snprintf(buf, sizeof buf, "%02d%02d%02d%02d%02d%02dZ", year % 100, t.tm_mon + 1, t.tm_mday, t.tm_hour,
                      t.tm_min, t.tm_sec);
        return tlv(0x17, buf);
    }
    std::snprintf(buf, sizeof buf, "%04d%02d%02d%02d%02d%02dZ", year, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min,
                  t.tm_sec);
    return tlv(0x18, buf);
}

} // namespace

// ---------------------------------------------------------------- RSA

bool rsa_generate(int bits, RsaKey& out, std::string& error) {
    const Num e{65537};
    for (int attempt = 0; attempt < 10; ++attempt) {
        Num p, q;
        if (!random_prime(static_cast<std::size_t>(bits / 2), p) ||
            !random_prime(static_cast<std::size_t>(bits / 2), q)) {
            error = "não foi possível gerar números aleatórios";
            return false;
        }
        if (cmp(p, q) == 0) continue;
        if (cmp(p, q) < 0) std::swap(p, q);
        Num n = mul(p, q);
        if (bit_length(n) != static_cast<std::size_t>(bits)) continue;
        Num p1 = sub(p, Num{1}), q1 = sub(q, Num{1});
        Num d = mod_inverse(e, mul(p1, q1));
        Num qinv = mod_inverse(q, p);
        if (d.empty() || qinv.empty()) continue;
        out.n = to_bytes(n);
        out.e = to_bytes(e);
        out.d = to_bytes(d);
        out.p = to_bytes(p);
        out.q = to_bytes(q);
        out.dp = to_bytes(mod(d, p1));
        out.dq = to_bytes(mod(d, q1));
        out.qinv = to_bytes(qinv);
        std::string test = rsa_sign_sha256(out, "mindstone");
        if (rsa_verify_sha256(out.n, out.e, "mindstone", test)) return true;
    }
    error = "a geração da chave RSA falhou";
    return false;
}

std::string rsa_sign_sha256(const RsaKey& key, const std::string& message) {
    Num n = from_bytes(key.n);
    if (n.empty() || !(n[0] & 1)) return "";
    std::size_t k = (bit_length(n) + 7) / 8;
    std::string em = pkcs1_encoded(message, k);
    if (em.empty()) return "";
    return to_bytes(Mont(n).pow(from_bytes(em), from_bytes(key.d)), k);
}

bool rsa_verify_sha256(const std::string& n_bytes, const std::string& e_bytes, const std::string& message,
                       const std::string& signature) {
    Num n = from_bytes(n_bytes);
    if (n.empty() || !(n[0] & 1)) return false;
    std::size_t k = (bit_length(n) + 7) / 8;
    Num s = from_bytes(signature);
    if (signature.size() != k || cmp(s, n) >= 0) return false;
    std::string em = pkcs1_encoded(message, k);
    return !em.empty() && to_bytes(Mont(n).pow(s, from_bytes(e_bytes)), k) == em;
}

std::string rsa_public_key_info(const RsaKey& key) {
    std::string pub = seq(der_uint(key.n) + der_uint(key.e));
    return seq(seq(kOidRsa + kDerNull) + tlv(0x03, std::string(1, '\0') + pub));
}

std::string rsa_private_key_info(const RsaKey& key) {
    std::string rsa = seq(der_uint(std::string(1, '\0')) + der_uint(key.n) + der_uint(key.e) + der_uint(key.d) +
                          der_uint(key.p) + der_uint(key.q) + der_uint(key.dp) + der_uint(key.dq) +
                          der_uint(key.qinv));
    return seq(der_uint(std::string(1, '\0')) + seq(kOidRsa + kDerNull) + tlv(0x04, rsa));
}

bool generate_signing_key(const std::string& common_name, std::int64_t now, SigningKey& out, std::string& error) {
    if (!rsa_generate(2048, out.key, error)) return false;
    std::time_t t = static_cast<std::time_t>(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    std::tm until = tm;
    if (until.tm_mon == 1 && until.tm_mday == 29) until.tm_mday = 28;
    std::string serial(16, '\0');
    if (!random_bytes(&serial[0], serial.size())) {
        error = "não foi possível gerar números aleatórios";
        return false;
    }
    serial[0] = static_cast<char>((serial[0] & 0x7f) | 0x40);
    std::string alg = seq(kOidSha256Rsa + kDerNull);
    std::string name = seq(tlv(0x31, seq(kOidCommonName + tlv(0x0c, common_name))));
    std::string validity = seq(der_time(tm, tm.tm_year + 1900) + der_time(until, until.tm_year + 1900 + 50));
    std::string tbs = seq(tlv(0xa0, der_uint(std::string(1, '\x02'))) + der_uint(serial) + alg + name + validity +
                          name + rsa_public_key_info(out.key));
    std::string sig = rsa_sign_sha256(out.key, tbs);
    out.certificate = seq(tbs + alg + tlv(0x03, std::string(1, '\0') + sig));
    return true;
}

std::string signing_key_to_pem(const SigningKey& key) {
    return pem_block("PRIVATE KEY", rsa_private_key_info(key.key)) + pem_block("CERTIFICATE", key.certificate);
}

bool signing_key_from_pem(const std::string& text, SigningKey& out, std::string& error) {
    out = SigningKey{};
    bool have_key = false;
    std::vector<std::string> certs;
    std::size_t pos = 0;
    while ((pos = text.find("-----BEGIN ", pos)) != std::string::npos) {
        std::size_t type_start = pos + 11;
        std::size_t type_end = text.find("-----", type_start);
        if (type_end == std::string::npos) break;
        std::string type = text.substr(type_start, type_end - type_start);
        std::string end_marker = "-----END " + type + "-----";
        std::size_t body_end = text.find(end_marker, type_end);
        if (body_end == std::string::npos) {
            error = "bloco " + type + " sem fim";
            return false;
        }
        std::string der;
        if (!base64_decode(text.substr(type_end + 5, body_end - type_end - 5), der)) {
            error = "bloco " + type + " com base64 inválido";
            return false;
        }
        pos = body_end + end_marker.size();
        if (type == "CERTIFICATE") {
            certs.push_back(der);
        } else if (type == "PRIVATE KEY" || type == "RSA PRIVATE KEY") {
            if (have_key) continue;
            bool ok = type == "PRIVATE KEY" ? parse_pkcs8(der, out.key, error) : parse_pkcs1(der, out.key);
            if (!ok) {
                if (error.empty()) error = "chave privada inválida";
                return false;
            }
            have_key = true;
        } else if (type == "ENCRYPTED PRIVATE KEY") {
            error = "a chave privada está protegida por senha; tire a senha com\n"
                    "  openssl pkcs8 -in chave.pem -out chave-sem-senha.pem";
            return false;
        } else if (type == "EC PRIVATE KEY" || type == "DSA PRIVATE KEY") {
            error = "só chaves RSA servem para assinar o APK";
            return false;
        }
    }
    if (!have_key) {
        error = "nenhuma chave privada (BEGIN PRIVATE KEY) no arquivo";
        return false;
    }
    // The certificate whose public key is this key (a file can hold a chain).
    std::string spki = rsa_public_key_info(out.key);
    for (const auto& c : certs) {
        if (c.find(spki) != std::string::npos) {
            out.certificate = c;
            return true;
        }
    }
    error = certs.empty() ? "nenhum certificado (BEGIN CERTIFICATE) no arquivo"
                          : "nenhum certificado do arquivo é dessa chave";
    return false;
}

} // namespace stone::crypto
