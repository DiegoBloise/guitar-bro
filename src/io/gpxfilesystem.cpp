#include "gpxfilesystem.h"

#include <QIODevice>

#include "qzipreader_p.h"

namespace GpxFileSystem {

namespace {

constexpr quint32 kSectorSize = 0x1000;

class BitReader {
public:
    explicit BitReader(const QByteArray &data) : m_data(data) {}

    bool end() const { return m_pos >= static_cast<quint64>(m_data.size()) * 8; }
    quint64 byteOffset() const { return m_pos / 8; }

    // Bits are stored most-significant-bit first within each byte.
    uint readBits(int count) {
        uint value = 0;
        for (int i = count - 1; i >= 0; --i)
            value |= static_cast<uint>(readBit()) << i;
        return value;
    }

    // GPX compressed streams store small integers least-significant-bit first.
    uint readReversed(int count) {
        uint value = 0;
        for (int i = 0; i < count; ++i)
            value |= static_cast<uint>(readBit()) << i;
        return value;
    }

private:
    int readBit() {
        if (end())
            return 0;
        const quint8 byte = static_cast<quint8>(m_data[static_cast<int>(m_pos / 8)]);
        const int shift = 7 - static_cast<int>(m_pos % 8);
        ++m_pos;
        return (byte >> shift) & 1;
    }

    const QByteArray &m_data;
    quint64 m_pos = 0;
};

quint32 le32At(const QByteArray &b, int offset) {
    if (offset < 0 || offset + 4 > b.size())
        return 0;
    return static_cast<quint32>(static_cast<quint8>(b[offset])) |
           (static_cast<quint32>(static_cast<quint8>(b[offset + 1])) << 8) |
           (static_cast<quint32>(static_cast<quint8>(b[offset + 2])) << 16) |
           (static_cast<quint32>(static_cast<quint8>(b[offset + 3])) << 24);
}

QString cStringAt(const QByteArray &b, int offset, int maxLength) {
    QByteArray out;
    out.reserve(maxLength);
    for (int i = 0; i < maxLength && offset + i < b.size(); ++i) {
        const char c = b[offset + i];
        if (c == '\0')
            break;
        out.append(c);
    }
    return QString::fromLatin1(out);
}

// BCFZ is a byte-oriented LZ stream wrapping a BCFS sector container.
QByteArray inflateBcfz(const QByteArray &stream, quint32 expectedLength) {
    BitReader bits(stream);
    QByteArray out;
    out.reserve(expectedLength);

    while (!bits.end() && bits.byteOffset() < expectedLength) {
        if (bits.readBits(1) == 1) {
            const int width = static_cast<int>(bits.readBits(4));
            if (width == 0)
                continue;
            const uint offset = bits.readReversed(width);
            const uint count = bits.readReversed(width);
            if (offset == 0 || offset > static_cast<uint>(out.size()))
                continue;
            const int start = out.size() - static_cast<int>(offset);
            const int n = qMin(static_cast<int>(count), static_cast<int>(offset));
            for (int i = 0; i < n; ++i)
                out.append(out.at(start + i));
        } else {
            const uint count = bits.readReversed(2);
            for (uint i = 0; i < count; ++i)
                out.append(static_cast<char>(bits.readBits(8)));
        }
    }
    return out;
}

// BCFS stores files in 4096-byte sectors; sector 0 is the BCFS header itself.
Container parseBcfs(const QByteArray &raw) {
    Container out;

    // O cabeçalho BCFS de 4 bytes é consumido antes da leitura dos setores.
    const QByteArray body = raw.startsWith("BCFS") ? raw.mid(4) : raw;
    const QByteArray &bcfs = body;

    for (quint32 offset = kSectorSize; offset + 0x98 < static_cast<quint32>(bcfs.size());
         offset += kSectorSize) {
        if (le32At(bcfs, static_cast<int>(offset)) != 2)
            continue;

        const QString name = cStringAt(bcfs, static_cast<int>(offset + 4), 127);
        const quint32 fileSize = le32At(bcfs, static_cast<int>(offset + 0x8C));
        const quint32 blockTable = offset + 0x94;
        if (name.isEmpty() || fileSize == 0 || fileSize > 64 * 1024 * 1024)
            continue;

        QByteArray contents;
        for (quint32 i = 0;; ++i) {
            const quint32 block = le32At(bcfs, static_cast<int>(blockTable + i * 4));
            if (block == 0 || block > static_cast<quint32>(bcfs.size()) / kSectorSize)
                break;
            const int start = static_cast<int>(block * kSectorSize);
            QByteArray sector = bcfs.mid(start, kSectorSize);
            if (sector.size() < static_cast<int>(kSectorSize))
                sector.append(QByteArray(kSectorSize - sector.size(), '\0'));
            contents.append(sector);
        }
        contents.truncate(static_cast<qsizetype>(fileSize));
        out.entries.push_back({name, contents});
        if (name == QStringLiteral("VERSION"))
            out.version = QString::fromUtf8(contents).trimmed();
    }
    return out;
}

} // namespace

QByteArray Container::file(const QString &name) const {
    for (const Entry &e : entries) {
        if (e.name.compare(name, Qt::CaseInsensitive) == 0)
            return e.data;
    }
    return {};
}

QString Container::fileAsString(const QString &name) const {
    return QString::fromUtf8(file(name));
}

Container read(QIODevice *device) {
    Container out;
    if (!device || !device->isReadable())
        return out;

    const QByteArray head = device->peek(8);
    if (head.startsWith("PK\x03\x04")) {
        QZipReader zip(device);
        for (const QZipReader::FileInfo &fi : zip.fileInfoList()) {
            if (fi.isFile)
                out.entries.push_back({fi.filePath, zip.fileData(fi.filePath)});
        }
        out.version = QString::fromUtf8(out.file("VERSION")).trimmed();
        return out;
    }

    if (head.startsWith("BCFZ")) {
        const QByteArray raw = device->readAll();
        if (raw.size() < 8)
            return out;
        const quint32 expected = le32At(raw, 4);
        const QByteArray bcfs = inflateBcfz(raw.mid(8), expected);
        return parseBcfs(bcfs);
    }

    if (head.startsWith("BCFS")) {
        const QByteArray raw = device->readAll();
        return parseBcfs(raw);
    }
    return out;
}

} // namespace GpxFileSystem
