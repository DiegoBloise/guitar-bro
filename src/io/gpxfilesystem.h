#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

class QIODevice;

namespace GpxFileSystem {

struct Entry {
    QString name;
    QByteArray data;
};

struct Container {
    QList<Entry> entries;
    QString version;

    QByteArray file(const QString &name) const;
    QString fileAsString(const QString &name) const;
};

// Lê containers BCFZ/BCFS (GPX 6) e ZIP (GPX 7). Não modifica o arquivo de entrada.
Container read(QIODevice *device);

} // namespace GpxFileSystem
