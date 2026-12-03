#pragma once

#include <QByteArray>

namespace GpxDetector {

enum class Version { Unknown, Gpx6, Gpx7 };

struct Info {
    Version version = Version::Unknown;
    bool supported() const { return version != Version::Unknown; }
    QString toString() const;
};

Info detect(const QByteArray &header);

} // namespace GpxDetector
