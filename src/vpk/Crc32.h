#pragma once
#include <QByteArray>
#include <cstdint>

namespace d2cm {

/// Standard CRC-32 (IEEE 802.3, reflected 0xEDB88320) as used by VPK entries.
class Crc32 {
public:
    void update(const char* data, qsizetype len);
    void update(const QByteArray& d) { update(d.constData(), d.size()); }
    uint32_t value() const { return ~m_crc; }
    static uint32_t of(const QByteArray& d);

private:
    uint32_t m_crc = 0xFFFFFFFFu;
};

} // namespace d2cm
