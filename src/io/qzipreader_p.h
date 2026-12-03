#pragma once

// Leitor ZIP mínimo, original, para containers GPX 7.
// Suporta entradas stored (método 0) e deflate (método 8) via zlib.

#include <QByteArray>
#include <QList>
#include <QString>
#include <QIODevice>

class QZipReader {
public:
    struct FileInfo {
        QString filePath;
        bool isFile = true;
    };

    explicit QZipReader(QIODevice *device);
    ~QZipReader();

    QList<FileInfo> fileInfoList() const;
    QByteArray fileData(const QString &name) const;

private:
    struct Entry {
        QString name;
        quint32 method = 0;
        quint32 compressedSize = 0;
        quint32 uncompressedSize = 0;
        quint64 localHeaderOffset = 0;
    };

    QByteArray m_data;
    QList<Entry> m_entries;
};
