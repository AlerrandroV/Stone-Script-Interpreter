#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Reading ZIP files (APKs, packages): no ZIP64, no encryption.
namespace stone::zip {

struct ZipEntry {
    std::string name;
    std::uint16_t version_made = 20, version_needed = 20, flags = 0, method = 0, time = 0, date = 0;
    std::uint32_t crc = 0, usize = 0, external_attr = 0;
    std::uint16_t internal_attr = 0;
    std::string data;  // as stored (compressed or not)
};

constexpr std::uint32_t kLocalSig = 0x04034b50, kCentralSig = 0x02014b50, kEndSig = 0x06054b50;

// Finds the end of central directory record. Returns its offset or npos.
std::size_t find_eocd(const std::string& z);
// Lists the entries, with their data as stored.
bool read_zip(const std::string& z, std::vector<ZipEntry>& out, std::string& error);
// DEFLATE (RFC 1951) data to `size` bytes whose CRC-32 must be `crc`.
bool inflate(const std::string& in, std::uint32_t size, std::uint32_t crc, std::string& out);
bool inflate(const std::string& in, std::uint32_t size, std::string& out);  // the same, unchecked
// The entry's content, uncompressed and checked.
bool extract(const ZipEntry& e, std::string& out, std::string& error);

} // namespace stone::zip
