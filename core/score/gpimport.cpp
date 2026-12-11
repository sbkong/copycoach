// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/score/gpimport.h"

#include "core/io/limits.h"
#include "core/score/gpifcontext.h"

#include <filereader.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

// The archive side of the Guitar Pro import: the file's bytes, the size check on the zip directory, and the XML
// handed to the GPIF reader (gpifreader.cpp).
namespace cc::score
{

namespace
{

constexpr const char *gpifEntry = "Content/score.gpif";

std::uint32_t le32(const std::vector<unsigned char> &bytes, std::size_t at)
{
    return static_cast<std::uint32_t>(bytes[at]) | (static_cast<std::uint32_t>(bytes[at + 1]) << 8U)
        | (static_cast<std::uint32_t>(bytes[at + 2]) << 16U) | (static_cast<std::uint32_t>(bytes[at + 3]) << 24U);
}

std::uint16_t le16(const std::vector<unsigned char> &bytes, std::size_t at)
{
    return static_cast<std::uint16_t>(static_cast<std::uint32_t>(bytes[at])
                                      | (static_cast<std::uint32_t>(bytes[at + 1]) << 8U));
}

/// Where the zip's end-of-central-directory record starts: it sits in the last 64 KiB (the comment's limit).
std::optional<std::size_t> endOfDirectory(const std::vector<unsigned char> &bytes)
{
    constexpr std::size_t recordBytes = 22;
    constexpr std::size_t maxComment = 65535;
    constexpr std::uint32_t signature = 0x06054b50U;
    if (bytes.size() < recordBytes) {
        return std::nullopt;
    }
    const std::size_t lowest = bytes.size() > recordBytes + maxComment ? bytes.size() - recordBytes - maxComment : 0;
    for (std::size_t at = bytes.size() - recordBytes + 1; at-- > lowest;) {
        if (le32(bytes, at) == signature) {
            return at;
        }
    }
    return std::nullopt;
}

/// The size an entry says it unpacks to, read from the zip's central directory, so nothing is inflated before
/// the limit is checked (the inflater allocates what the directory declares). nullopt: no such entry.
std::optional<std::size_t> declaredSize(const std::vector<unsigned char> &bytes, std::string_view name)
{
    constexpr std::size_t entryBytes = 46;
    constexpr std::uint32_t signature = 0x02014b50U;
    const std::optional<std::size_t> end = endOfDirectory(bytes);
    if (!end) {
        return std::nullopt;
    }
    std::size_t at = le32(bytes, *end + 16);
    for (std::uint16_t left = le16(bytes, *end + 10); left > 0; --left) {
        if (at + entryBytes > bytes.size() || le32(bytes, at) != signature) {
            return std::nullopt;
        }
        const std::size_t nameBytes = le16(bytes, at + 28);
        const std::size_t next = at + entryBytes + nameBytes + le16(bytes, at + 30) + le16(bytes, at + 32);
        if (next > bytes.size()) {
            return std::nullopt;
        }
        const std::string_view entry(reinterpret_cast<const char *>(&bytes[at + entryBytes]), // NOLINT bytes as text
                                     nameBytes);
        if (entry == name) {
            return le32(bytes, at + 24);
        }
        at = next;
    }
    return std::nullopt;
}

Result<std::vector<unsigned char>> readArchive(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return fail(ErrorCode::FileNotFound, path.string());
    }
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size < 0 || std::cmp_greater(size, maxGpArchiveBytes)) {
        return fail(ErrorCode::FileCorrupt, path.string(), "the file is larger than a Guitar Pro file can be");
    }
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char *>(bytes.data()), size); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    if (!file) {
        return fail(ErrorCode::FileCorrupt, path.string(), "the file could not be read to its end");
    }
    return bytes;
}

/// Says which Guitar Pro format the bytes are when they are not a .gp zip, for the error text.
Error notGpError(const std::vector<unsigned char> &bytes, const std::filesystem::path &path)
{
    constexpr std::string_view oldMagic = "FICHIER GUITAR PRO"; // .gp3 .gp4 .gp5, after a length byte
    constexpr std::string_view gpxMagic = "BCF"; // .gpx: BCFZ (packed) or BCFS
    const std::string_view head(reinterpret_cast<const char *>(bytes.data()), // NOLINT bytes as text
                                std::min<std::size_t>(bytes.size(), 32));
    if (head.size() > 1 && head.substr(1).starts_with(oldMagic)) {
        return Error{ErrorCode::Unsupported, path.string(), "Guitar Pro 3 to 5 files (.gp3 .gp4 .gp5) are not read"};
    }
    if (head.starts_with(gpxMagic)) {
        return Error{ErrorCode::Unsupported, path.string(), "Guitar Pro 6 files (.gpx) are not read"};
    }
    return Error{ErrorCode::FileCorrupt, path.string(), "not a Guitar Pro 7 or 8 file (no Content/score.gpif)"};
}

} // namespace

Result<ScoreImport> importGp(const std::filesystem::path &path, model::IdGenerator &ids)
{
    Result<std::vector<unsigned char>> bytes = readArchive(path);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    const std::optional<std::size_t> size = declaredSize(*bytes, gpifEntry);
    if (!size) {
        return std::unexpected(notGpError(*bytes, path));
    }
    if (*size > maxGpifBytes) {
        return fail(ErrorCode::FileCorrupt, path.string(), "the score inside the file is too large");
    }
    std::string xml;
    try { // the zip reader (miniz-cpp behind Verovio's ZipFileReader) throws on a damaged archive
        vrv::ZipFileReader zip;
        zip.LoadBytes(*bytes);
        xml = zip.ReadTextFile(gpifEntry);
    } catch (const std::exception &e) {
        return fail(ErrorCode::FileCorrupt, path.string(), e.what());
    }
    if (xml.empty()) {
        return fail(ErrorCode::FileCorrupt, path.string(), "the score inside the file could not be unpacked");
    }
    return importGpifData(xml, path, ids);
}

Result<ScoreImport> importGpifData(std::string_view xml, const std::filesystem::path &path, model::IdGenerator &ids)
{
    pugi::xml_document doc;
    const pugi::xml_parse_result parsed = doc.load_buffer(xml.data(), xml.size());
    if (!parsed) {
        return fail(ErrorCode::FileCorrupt, path.string(), parsed.description());
    }
    const pugi::xml_node root = doc.child("GPIF");
    if (root.empty()) {
        return fail(ErrorCode::FileCorrupt, path.string(), "not a Guitar Pro score (no GPIF element)");
    }
    detail::GpifReader reader;
    reader.ids = &ids;
    reader.path = path.string();
    if (Result<void> r = detail::readGpif(reader, root); !r) {
        return std::unexpected(r.error());
    }
    return std::move(reader.out);
}

} // namespace cc::score
