#include "common/SettingsManager.h"

#include "common/ExportNaming.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace riseit
{
namespace
{

std::string escapeJsonString(std::string_view input)
{
    std::string out;
    out.reserve(input.size() + 8U);
    for (char rawCh : input)
    {
        const auto ch = static_cast<unsigned char>(rawCh);
        switch (ch)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (ch < 0x20U)
                {
                    constexpr char hex[] = "0123456789abcdef";
                    out += "\\u00";
                    out.push_back(hex[(ch >> 4U) & 0x0FU]);
                    out.push_back(hex[ch & 0x0FU]);
                }
                else
                {
                    out.push_back(rawCh);
                }
                break;
        }
    }
    return out;
}

void skipWs(std::string_view s, std::size_t& pos) noexcept
{
    while (pos < s.size())
    {
        const char c = s[pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
            ++pos;
        else
            break;
    }
}

bool parseJsonString(std::string_view s, std::size_t& pos, std::string& out)
{
    skipWs(s, pos);
    if (pos >= s.size() || s[pos] != '"')
        return false;
    ++pos;
    out.clear();

    while (pos < s.size())
    {
        const char c = s[pos++];
        if (c == '"')
            return true;
        if (c == '\\')
        {
            if (pos >= s.size())
                return false;
            const char esc = s[pos++];
            switch (esc)
            {
                case '"':  out.push_back('"');  break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/');  break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                case 'u':
                {
                    if (pos + 4U > s.size())
                        return false;
                    unsigned int code = 0;
                    for (int i = 0; i < 4; ++i)
                    {
                        const char hc = s[pos++];
                        code <<= 4U;
                        if (hc >= '0' && hc <= '9') code |= static_cast<unsigned int>(hc - '0');
                        else if (hc >= 'a' && hc <= 'f') code |= static_cast<unsigned int>(10 + hc - 'a');
                        else if (hc >= 'A' && hc <= 'F') code |= static_cast<unsigned int>(10 + hc - 'A');
                        else return false;
                    }
                    if (code <= 0x7FU)
                    {
                        out.push_back(static_cast<char>(code));
                    }
                    else if (code <= 0x7FFU)
                    {
                        out.push_back(static_cast<char>(0xC0U | (code >> 6U)));
                        out.push_back(static_cast<char>(0x80U | (code & 0x3FU)));
                    }
                    else
                    {
                        out.push_back(static_cast<char>(0xE0U | (code >> 12U)));
                        out.push_back(static_cast<char>(0x80U | ((code >> 6U) & 0x3FU)));
                        out.push_back(static_cast<char>(0x80U | (code & 0x3FU)));
                    }
                    break;
                }
                default:
                    return false;
            }
        }
        else
        {
            out.push_back(c);
        }
    }
    return false;
}

bool parseJsonInt(std::string_view s, std::size_t& pos, int& out)
{
    skipWs(s, pos);
    if (pos >= s.size())
        return false;

    const std::size_t start = pos;
    if (s[pos] == '-')
        ++pos;
    bool hasDigit = false;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9')
    {
        hasDigit = true;
        ++pos;
    }
    if (!hasDigit)
        return false;

    try
    {
        out = std::stoi(std::string(s.substr(start, pos - start)));
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool skipUnknownJsonValue(std::string_view s, std::size_t& pos)
{
    skipWs(s, pos);
    if (pos >= s.size())
        return false;

    const char c = s[pos];
    if (c == '"')
    {
        std::string dummy;
        return parseJsonString(s, pos, dummy);
    }
    if (c == '{' || c == '[')
    {
        const char open = c;
        const char close = (c == '{') ? '}' : ']';
        int depth = 1;
        ++pos;
        while (pos < s.size() && depth > 0)
        {
            if (s[pos] == '"')
            {
                std::string dummy;
                if (!parseJsonString(s, pos, dummy))
                    return false;
                continue;
            }
            if (s[pos] == open) ++depth;
            else if (s[pos] == close) --depth;
            ++pos;
        }
        return depth == 0;
    }
    while (pos < s.size())
    {
        const char k = s[pos];
        if (k == ',' || k == '}' || k == ']' || k == ' ' || k == '\t' || k == '\r' || k == '\n')
            break;
        ++pos;
    }
    return true;
}

} // namespace

SettingsManager::SettingsManager(std::filesystem::path settingsFilePath,
                                 std::filesystem::path defaultExportDirectory)
    : settingsFilePath_(std::move(settingsFilePath)),
      defaultExportDir_(std::move(defaultExportDirectory))
{
}

GlobalSettings SettingsManager::sanitize(const GlobalSettings& raw)
{
    GlobalSettings s;
    s.schemaVersion = 1;
    s.exportDirectory = raw.exportDirectory;
    if (raw.exportSampleRate == 44100 || raw.exportSampleRate == 48000)
        s.exportSampleRate = raw.exportSampleRate;
    else
        s.exportSampleRate = 0;

    if (raw.uiScalePercent == 100 || raw.uiScalePercent == 125
        || raw.uiScalePercent == 150 || raw.uiScalePercent == 200)
    {
        s.uiScalePercent = raw.uiScalePercent;
    }
    else
    {
        s.uiScalePercent = 100;
    }
    s.accentColor = raw.accentColor;
    return s;
}

std::string SettingsManager::serializeJson(const GlobalSettings& raw)
{
    const GlobalSettings s = sanitize(raw);
    std::ostringstream oss;
    oss << "{\n"
        << "  \"schemaVersion\": " << s.schemaVersion << ",\n"
        << "  \"exportDirectory\": \"" << escapeJsonString(s.exportDirectory) << "\",\n"
        << "  \"exportSampleRate\": " << s.exportSampleRate << ",\n"
        << "  \"uiScalePercent\": " << s.uiScalePercent << ",\n"
        << "  \"accentColor\": \"" << std::hex << std::uppercase << std::setfill('0') << std::setw(8) << s.accentColor << std::dec << "\"\n"
        << "}\n";
    return oss.str();
}

bool SettingsManager::parseJson(std::string_view jsonText, GlobalSettings& outSettings)
{
    std::size_t pos = 0;
    skipWs(jsonText, pos);
    if (pos >= jsonText.size() || jsonText[pos] != '{')
        return false;
    ++pos;

    GlobalSettings parsed;
    skipWs(jsonText, pos);
    if (pos < jsonText.size() && jsonText[pos] == '}')
    {
        outSettings = sanitize(parsed);
        return true;
    }

    while (pos < jsonText.size())
    {
        std::string key;
        if (!parseJsonString(jsonText, pos, key))
            return false;

        skipWs(jsonText, pos);
        if (pos >= jsonText.size() || jsonText[pos] != ':')
            return false;
        ++pos;

        if (key == "schemaVersion")
        {
            if (!parseJsonInt(jsonText, pos, parsed.schemaVersion))
                return false;
        }
        else if (key == "exportDirectory")
        {
            if (!parseJsonString(jsonText, pos, parsed.exportDirectory))
                return false;
        }
        else if (key == "exportSampleRate")
        {
            if (!parseJsonInt(jsonText, pos, parsed.exportSampleRate))
                return false;
        }
        else if (key == "uiScalePercent")
        {
            if (!parseJsonInt(jsonText, pos, parsed.uiScalePercent))
                return false;
        }
        else if (key == "accentColor")
        {
            std::string hexStr;
            if (!parseJsonString(jsonText, pos, hexStr))
                return false;
            try
            {
                parsed.accentColor = static_cast<std::uint32_t>(std::stoul(hexStr, nullptr, 16));
            }
            catch (...)
            {
                parsed.accentColor = 0xff22c8ffU;
            }
        }
        else
        {
            if (!skipUnknownJsonValue(jsonText, pos))
                return false;
        }

        skipWs(jsonText, pos);
        if (pos >= jsonText.size())
            return false;
        if (jsonText[pos] == ',')
        {
            ++pos;
            continue;
        }
        if (jsonText[pos] == '}')
        {
            outSettings = sanitize(parsed);
            return true;
        }
        return false;
    }

    return false;
}

GlobalSettings SettingsManager::load() const
{
    GlobalSettings defaults;
    std::error_code ec;
    if (settingsFilePath_.empty() || !std::filesystem::exists(settingsFilePath_, ec) || ec)
        return defaults;

    const auto fileSize = std::filesystem::file_size(settingsFilePath_, ec);
    if (ec || fileSize == 0U || fileSize > 256U * 1024U)
        return defaults;

    std::ifstream ifs(settingsFilePath_, std::ios::binary);
    if (!ifs)
        return defaults;

    std::string content(static_cast<std::size_t>(fileSize), '\0');
    ifs.read(content.data(), static_cast<std::streamsize>(fileSize));
    if (!ifs)
        return defaults;

    GlobalSettings loaded;
    if (!parseJson(content, loaded))
        return defaults;
    return loaded;
}

SettingsSaveResult SettingsManager::save(const GlobalSettings& settings) const
{
    SettingsSaveResult out;
    if (settingsFilePath_.empty())
    {
        out.error = "Settings file path is empty.";
        return out;
    }

    const std::string text = serializeJson(settings);
    const std::span<const std::uint8_t> bytes(
        reinterpret_cast<const std::uint8_t*>(text.data()),
        text.size());

    const auto writeRes = writeFileAtomic(settingsFilePath_, bytes, /*allowOverwrite=*/true);
    out.ok = writeRes.ok;
    out.error = writeRes.error;
    return out;
}

std::filesystem::path SettingsManager::resolveExportDirectory(const GlobalSettings& settings) const
{
    if (!settings.exportDirectory.empty())
        return std::filesystem::path(settings.exportDirectory);
    return defaultExportDir_;
}

bool SettingsManager::isLikelyOneDrivePath(const std::filesystem::path& path)
{
    const auto u8 = path.u8string();
    std::string lower;
    lower.reserve(u8.size());
    for (auto ch : u8)
    {
        const auto byte = static_cast<unsigned char>(ch);
        if (byte >= 'A' && byte <= 'Z')
            lower.push_back(static_cast<char>(byte + ('a' - 'A')));
        else
            lower.push_back(static_cast<char>(byte));
    }
    return lower.find("onedrive") != std::string::npos;
}

} // namespace riseit
