#include "gpxdetector.h"

#include <QString>

namespace GpxDetector {

QString Info::toString() const {
    switch (version) {
    case Version::Gpx6: return QStringLiteral("GPX 6.0 (BCFZ/BCFS)");
    case Version::Gpx7: return QStringLiteral("GPX 7.0 (ZIP)");
    default: return QStringLiteral("desconhecido");
    }
}

Info detect(const QByteArray &header) {
    Info info;
    if (header.size() < 8)
        return info;

    const bool bcfz = header.startsWith("BCFZ") || header.startsWith("BCFS");
    if (bcfz) {
        // BCFZ/BCFS 6.0: descritor de configuração após o cabeçalho.
        info.version = Version::Gpx6;
        return info;
    }
    if (header.startsWith("PK\x03\x04"))
        info.version = Version::Gpx7;
    return info;
}

} // namespace GpxDetector
