#include "stone/apk.hpp"

#include "stone/crypto.hpp"
#include "stone/zip.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace stone {

const char kApkRuntimeMarker[] = "assets/mindstone-runtime.txt";
const char kApkGameBase[] = "assets/mindstone-game.apk";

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

using zip::ZipEntry;
using zip::kLocalSig;
using zip::kCentralSig;
using zip::kEndSig;
using zip::read_zip;
using zip::inflate;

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
                        kStartElementType = 0x0102, kEndElementType = 0x0103;
constexpr std::uint32_t kUtf8Flag = 1u << 8;
constexpr std::uint8_t kTypeReference = 0x01, kTypeString = 0x03, kTypeIntDec = 0x10, kTypeIntHex = 0x11;
constexpr std::uint32_t kNoString = 0xffffffffu;
constexpr std::uint32_t kAttrIcon = 0x01010002, kAttrResource = 0x01010025, kAttrRoundIcon = 0x0101052c;
constexpr std::uint32_t kAttrLabel = 0x01010001, kAttrName = 0x01010003, kAttrAuthorities = 0x01010018,
                        kAttrMinSdk = 0x0101020c, kAttrVersionCode = 0x0101021b, kAttrVersionName = 0x0101021c;

// The app has a place for a game's icon: this meta-data points to an icon
// resource made of a small WebP picture with the mark inside. The picture's
// file is found by the mark because release builds shorten its name. Android
// looks at the contents, not at the extension, so a PNG can take its place.
constexpr char kIconSlot[] = "mindstone.game_icon";
constexpr char kIconMark[] = "mindstone-game-icon-v1";
constexpr char kNoIconSlot[] = "este mindstone é de antes de os jogos terem ícone próprio; use um mais novo";

// What the game ended up with, for the IDE to show: see GameEngineInfo.kt.
constexpr char kEngineInfo[] = "assets/mindstone-engine.txt";

constexpr struct {
    const char* name;  // in project.cfg
    const char* abi;
} kProcessors[] = {{"arm64", "arm64-v8a"}, {"arm", "armeabi-v7a"}, {"x86_64", "x86_64"}, {"x86", "x86"}};

// "arm64-v8a" in "lib/arm64-v8a/libmindstone_jni.so", or "".
std::string abi_of(const std::string& name) {
    const std::size_t end = name.find('/', 4);
    return name.rfind("lib/", 0) == 0 && end != std::string::npos ? name.substr(4, end - 4) : std::string();
}

bool contains(const std::vector<std::string>& list, const std::string& item) {
    return std::find(list.begin(), list.end(), item) != list.end();
}

// Up to 0.1.0.59 the IDE itself became the game, and these are its parts to
// leave out. What only the IDE does: a game does not install anything.
bool is_ide_permission(const std::string& name) { return name == "android.permission.REQUEST_INSTALL_PACKAGES"; }

bool is_ide_file(const std::string& name) {
    static const std::string git = "/libmindstone_git.so";  // the history of projects, in every lib/ABI
    return name == "assets/mindstone-web.html" || name.rfind("assets/examples/", 0) == 0 ||
           name == "assets/licenses/libgit2.txt" ||
           (name.size() > git.size() && name.compare(name.size() - git.size(), git.size(), git) == 0);
}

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
            std::size_t at = p + str_start + rd(bytes, p + hs + std::size_t{4} * i, 4);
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
                for (std::uint32_t k = 0; k < n; ++k) u += static_cast<char16_t>(rd(bytes, at + std::size_t{2} * k, 2));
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
    std::uint32_t icon_slot = 0;
    std::vector<std::pair<std::size_t, std::size_t>> removed;  // where elements to leave out start and end
    int depth = 0, removing_at = 0;                            // removing_at: the depth of the element being left out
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
            } else if (type == kEndElementType && pass == 1) {
                if (depth-- == removing_at && removing_at != 0) {
                    removed.back().second = at + size;
                    removing_at = 0;
                }
            } else if (type == kStartElementType) {
                const std::size_t ext = at + hs;
                const std::string element = m.str(rd(b, ext + 4, 4));
                bool is_slot = false;
                if (pass == 1) ++depth;
                if (pass == 1 && element == "queries") {  // looking at other apps: only the IDE
                    removing_at = depth;
                    removed.emplace_back(at, at + size);
                }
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
                        if (element == "meta-data" && id == kAttrName) is_slot = raw_text == kIconSlot;
                        if (is_slot && id == kAttrResource && data_type == kTypeReference) icon_slot = data;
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
                    } else if (element == "uses-permission" && id == kAttrName &&
                               (is_ide_permission(raw_text) || (req.network.empty() && raw_text == "android.permission.INTERNET"))) {
                        removing_at = depth;
                        removed.emplace_back(at, at + size);
                    } else if (element == "application" && (id == kAttrIcon || id == kAttrRoundIcon)) {
                        if (!req.icon.empty()) {
                            wr(b, attr + 8, kNoString, 4);
                            b[attr + 15] = static_cast<char>(kTypeReference);
                            wr(b, attr + 16, icon_slot, 4);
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
    if (!req.icon.empty() && icon_slot == 0) {
        error = kNoIconSlot;
        return false;
    }
    for (auto it = removed.rbegin(); it != removed.rend(); ++it) b.erase(it->first, it->second - it->first);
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
        if (e.name == kApkRuntimeMarker || e.name == kApkGameBase) return true;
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

bool processors_to_abis(const std::string& text, std::vector<std::string>& abis, std::string& error) {
    const std::string usage = "use arm64, arm ou os dois, separados por vírgula";
    abis.clear();
    for (std::size_t at = 0; (at = text.find_first_not_of(", \t", at)) != std::string::npos;) {
        const std::size_t end = std::min(text.find_first_of(", \t", at), text.size());
        const std::string word = text.substr(at, end - at);
        at = end;
        std::string low = word, abi;
        for (char& c : low) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        for (const auto& p : kProcessors) {
            if (low == p.name) abi = p.abi;
        }
        if (abi.empty()) {
            error = "não conheço '" + word + "'; " + usage;
            return false;
        }
        if (!contains(abis, abi)) abis.push_back(abi);
    }
    if (abis.empty()) error = "está vazio; " + usage;
    return !abis.empty();
}

std::string abis_to_processors(const std::vector<std::string>& abis) {
    std::string out;
    for (const auto& p : kProcessors) {
        if (contains(abis, p.abi)) out += (out.empty() ? "" : ", ") + std::string(p.name);
    }
    return out;
}

bool make_apk(const ApkRequest& req, ApkResult& out, std::string& error) {
    if (!req.icon.empty() && req.icon.rfind("\x89PNG\r\n\x1a\n", 0) != 0) {
        error = "o ícone precisa ser uma imagem PNG";
        return false;
    }
    std::vector<ZipEntry> entries;
    if (!read_zip(req.runtime, entries, error)) return false;
    for (const ZipEntry& e : entries) {
        if (e.name != kApkGameBase) continue;
        std::string base;
        if (!zip::extract(e, base, error)) return false;
        std::vector<ZipEntry> inside;
        if (!read_zip(base, inside, error)) return false;
        entries = std::move(inside);
        break;
    }
    // The engine with Lua takes the place of the one without it, or is left out.
    const std::string engine = "/libmindstone_jni.so", lua_engine = "/libmindstone_lua.so";
    std::vector<std::string> abis;
    out.chosen = false;
    for (const ZipEntry& e : entries) {
        if (e.name == kEngineInfo) {
            error = "é um jogo já gerado, e pode não ter tudo que este usa; use o APK do mindstone";
            return false;
        }
        const std::string abi = abi_of(e.name);
        if (abi.empty()) continue;
        if (!contains(abis, abi)) abis.push_back(abi);
        if (e.name == "lib/" + abi + lua_engine) out.chosen = true;
    }
    for (const std::string& abi : req.abis) {
        if (contains(abis, abi)) continue;
        error = "não há motor para " + abis_to_processors({abi}) + "; este mindstone tem: " + abis_to_processors(abis);
        return false;
    }
    if (!req.abis.empty()) abis = req.abis;
    out.abis = abis;
    std::vector<ZipEntry> kept;
    ManifestInfo info;
    bool have_manifest = false, have_icon = req.icon.empty();
    for (auto& e : entries) {
        if (is_old_signature(e.name) || e.name == "assets/game.msb" || is_ide_file(e.name)) continue;
        if (const std::string abi = abi_of(e.name); !abi.empty()) {
            if (!contains(abis, abi)) continue;
            if (out.chosen) {
                const std::string unused = req.lua.empty() ? lua_engine : engine;
                if (e.name == "lib/" + abi + unused) continue;
                if (e.name == "lib/" + abi + lua_engine) e.name = "lib/" + abi + engine;
            }
        }
        if (!have_icon && e.method == 0 && e.name.rfind("res/", 0) == 0 && e.data.find(kIconMark) != std::string::npos) {
            kept.push_back(stored_entry(e.name, req.icon));
            have_icon = true;
            continue;
        }
        if (e.name == "AndroidManifest.xml") have_manifest = true;
        kept.push_back(std::move(e));
    }
    if (!have_manifest) {
        error = "o APK não tem AndroidManifest.xml";
        return false;
    }
    if (!have_icon) {
        error = kNoIconSlot;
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
    if (out.chosen) {
        const std::string info = "lua =" + (req.lua.empty() ? "" : " " + req.lua) + "\nprocessors = " +
                                 abis_to_processors(abis) + "\n" +
                                 (req.network.empty() ? "" : "network = " + req.network + "\n");
        kept.push_back(stored_entry(kEngineInfo, info));
    }

    std::size_t cd = 0, eocd = 0;
    std::string zip = write_zip(kept, cd, eocd);
    if (!sign_v2(zip, cd, eocd, req.key, out.apk, error)) return false;
    out.version_code = info.version_code;
    out.version_name = info.version_name;
    out.min_sdk = info.min_sdk;
    return true;
}

} // namespace stone
