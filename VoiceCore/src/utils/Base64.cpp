#include "utils/Base64.h"

#include <array>
#include <cstddef>

namespace voicecore::utils
{
namespace
{

constexpr char kBase64Alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "0123456789+/";

std::array<int, 256> CreateDecodeTable()
{
    std::array<int, 256> table;
    table.fill(-1);

    for (int index = 0; index < 64; ++index)
    {
        table[static_cast<std::size_t>(kBase64Alphabet[index])] = index;
    }

    return table;
}

const std::array<int, 256> kDecodeTable = CreateDecodeTable();

} // namespace

std::string Base64Encode(const std::vector<std::uint8_t>& data)
{
    if (data.empty())
    {
        return {};
    }

    std::string encoded;
    encoded.reserve(((data.size() + 2U) / 3U) * 4U);

    for (std::size_t index = 0; index < data.size(); index += 3U)
    {
        const std::uint8_t first = data[index];
        const bool has_second = (index + 1U) < data.size();
        const bool has_third = (index + 2U) < data.size();
        const std::uint8_t second = has_second ? data[index + 1U] : 0U;
        const std::uint8_t third = has_third ? data[index + 2U] : 0U;

        const std::uint32_t group =
            (static_cast<std::uint32_t>(first) << 16U) |
            (static_cast<std::uint32_t>(second) << 8U) |
            static_cast<std::uint32_t>(third);

        encoded.push_back(kBase64Alphabet[(group >> 18U) & 0x3FU]);
        encoded.push_back(kBase64Alphabet[(group >> 12U) & 0x3FU]);
        encoded.push_back(has_second ? kBase64Alphabet[(group >> 6U) & 0x3FU] : '=');
        encoded.push_back(has_third ? kBase64Alphabet[group & 0x3FU] : '=');
    }

    return encoded;
}

bool Base64Decode(const std::string& encoded, std::vector<std::uint8_t>& decoded)
{
    decoded.clear();

    if (encoded.empty())
    {
        return true;
    }

    if ((encoded.size() % 4U) != 0U)
    {
        return false;
    }

    const std::size_t padding =
        (encoded.back() == '=' ? 1U : 0U) +
        (encoded.size() > 1U && encoded[encoded.size() - 2U] == '=' ? 1U : 0U);

    decoded.reserve((encoded.size() / 4U) * 3U - padding);

    for (std::size_t index = 0; index < encoded.size(); index += 4U)
    {
        const char third = encoded[index + 2U];
        const char fourth = encoded[index + 3U];
        const bool has_padding = third == '=' || fourth == '=';

        if ((encoded[index + 1U] == '=') ||
            (third == '=' && fourth != '=') ||
            (has_padding && (index + 4U) != encoded.size()))
        {
            decoded.clear();
            return false;
        }

        std::uint32_t group = 0U;
        int valid_count = 0;

        for (std::size_t offset = 0; offset < 4U; ++offset)
        {
            const unsigned char current =
                static_cast<unsigned char>(encoded[index + offset]);

            if (current == '=')
            {
                group <<= 6U;
                continue;
            }

            const int decoded_value = kDecodeTable[current];
            if (decoded_value < 0)
            {
                decoded.clear();
                return false;
            }

            group = (group << 6U) | static_cast<std::uint32_t>(decoded_value);
            ++valid_count;
        }

        decoded.push_back(static_cast<std::uint8_t>((group >> 16U) & 0xFFU));

        if (encoded[index + 2U] != '=')
        {
            decoded.push_back(static_cast<std::uint8_t>((group >> 8U) & 0xFFU));
        }

        if (encoded[index + 3U] != '=')
        {
            decoded.push_back(static_cast<std::uint8_t>(group & 0xFFU));
        }

        if ((third == '=' && valid_count != 2) ||
            (fourth == '=' && third != '=' && valid_count != 3))
        {
            decoded.clear();
            return false;
        }
    }

    return true;
}

} // namespace voicecore::utils
