#include "qzipreader_p.h"

#include <QDataStream>
#include <QIODevice>
#include <zlib.h>

namespace {

constexpr quint32 kCentralDirSignature = 0x02014b50;
constexpr quint32 kEndOfCentralDirSignature = 0x06054b50;
constexpr quint32 kLocalHeaderSignature = 0x04034b50;

quint16 le16(const QByteArray &b, int off) {
    return static_cast<quint16>(static_cast<quint8>(b[off])) |
           (static_cast<quint16>(static_cast<quint8>(b[off + 1])) << 8);
}

quint32 le32(const QByteArray &b, int off) {
    return static_cast<quint32>(static_cast<quint8>(b[off])) |
           (static_cast<quint32>(static_cast<quint8>(b[off + 1])) << 8) |
           (static_cast<quint32>(static_cast<quint8>(b[off + 2])) << 16) |
           (static_cast<quint32>(static_cast<quint8>(b[off + 3])) << 24);
}

} // namespace

QZipReader::QZipReader(QIODevice *device) {
    if (device && device->isReadable() && !device->isSequential())
        m_data = device->readAll();

    if (m_data.size() < 22)
        return;

    // Localizar End of Central Directory.
    int eocd = -1;
    for (int i = m_data.size() - 22; i >= 0; --i) {
        if (le32(m_data, i) == kEndOfCentralDirSignature) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0)
        return;

    const quint16 count = le16(m_data, eocd + 10);
    quint32 offset = le32(m_data, eocd + 16);

    for (quint16 i = 0; i < count; ++i) {
        if (offset + 46 > static_cast<quint32>(m_data.size()) ||
            le32(m_data, offset) != kCentralDirSignature)
            break;

        Entry e;
        e.method = le16(m_data, offset + 10);
        e.compressedSize = le32(m_data, offset + 20);
        e.uncompressedSize = le32(m_data, offset + 24);
        const quint16 nameLen = le16(m_data, offset + 28);
        const quint16 extraLen = le16(m_data, offset + 30);
        const quint16 commentLen = le16(m_data, offset + 32);
        e.localHeaderOffset = le32(m_data, offset + 42);

        const QByteArray name = m_data.mid(offset + 46, nameLen);
        e.name = QString::fromUtf8(name);
        m_entries.push_back(e);

        offset += 46 + nameLen + extraLen + commentLen;
    }
}

QZipReader::~QZipReader() = default;

QList<QZipReader::FileInfo> QZipReader::fileInfoList() const {
    QList<FileInfo> result;
    for (const Entry &e : m_entries)
        result.push_back({e.name, true});
    return result;
}

QByteArray QZipReader::fileData(const QString &name) const {
    for (const Entry &e : m_entries) {
        if (e.name.compare(name, Qt::CaseInsensitive) != 0)
            continue;

        const int off = static_cast<int>(e.localHeaderOffset);
        if (off < 0 || off + 30 > m_data.size() ||
            le32(m_data, off) != kLocalHeaderSignature)
            return {};

        const quint16 nameLen = le16(m_data, off + 26);
        const quint16 extraLen = le16(m_data, off + 28);
        const int dataStart = off + 30 + nameLen + extraLen;
        const QByteArray compressed = m_data.mid(dataStart, e.compressedSize);

        if (e.method == 0)
            return compressed;
        if (e.method != 8)
            return {};

        QByteArray out;
        out.resize(e.uncompressedSize);
        z_stream stream{};
        stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(compressed.constData()));
        stream.avail_in = static_cast<uInt>(compressed.size());
        stream.next_out = reinterpret_cast<Bytef *>(out.data());
        stream.avail_out = static_cast<uInt>(out.size());
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
            return {};
        const int status = inflate(&stream, Z_FINISH);
        inflateEnd(&stream);
        if (status != Z_STREAM_END)
            return {};
        out.resize(stream.total_out);
        return out;
    }
    return {};
}
