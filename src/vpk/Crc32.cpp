#include "Crc32.h"

#include <array>

namespace d2cm {

namespace {
constexpr std::array<uint32_t, 256> makeTable()
{
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : (c >> 1);
        t[i] = c;
    }
    return t;
}
constexpr auto kTable = makeTable();
} // namespace

void Crc32::update(const char* data, qsizetype len)
{
    uint32_t c = m_crc;
    for (qsizetype i = 0; i < len; ++i)
        c = kTable[(c ^ static_cast<uint8_t>(data[i])) & 0xFFu] ^ (c >> 8);
    m_crc = c;
}

uint32_t Crc32::of(const QByteArray& d)
{
    Crc32 c;
    c.update(d);
    return c.value();
}

} // namespace d2cm
