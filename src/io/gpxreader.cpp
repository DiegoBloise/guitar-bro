#include "gpxreader.h"

#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStringList>

#include "gpifreader.h"
#include "gpxdetector.h"
#include "gpxfilesystem.h"

Q_LOGGING_CATEGORY(lcGpx, "guitarbro.gpx")

ScoreIO::Result GpxReader::read(const QString &path) const {
    ScoreIO::Result result;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        result.notes << QStringLiteral("Não foi possível abrir o arquivo");
        return result;
    }

    const GpxDetector::Info info = GpxDetector::detect(file.peek(8));
    if (!info.supported()) {
        result.notes << QStringLiteral("Não é um GPX reconhecido");
        return result;
    }
    result.notes << QStringLiteral("Container: %1").arg(info.toString());

    const GpxFileSystem::Container container = GpxFileSystem::read(&file);
    if (!container.version.isEmpty())
        result.notes << QStringLiteral("Versão: %1").arg(container.version);
    QStringList names;
    for (const auto &entry : container.entries)
        names << entry.name;
    result.notes << QStringLiteral("Entradas: %1").arg(names.join(QStringLiteral(", ")));

    QByteArray gpif = container.file(QStringLiteral("Content/score.gpif"));
    if (gpif.isEmpty())
        gpif = container.file(QStringLiteral("score.gpif"));
    if (gpif.isEmpty()) {
        result.notes << QStringLiteral("score.gpif não encontrado no container");
        return result;
    }

    GpifReader gpifReader;
    result = gpifReader.read(gpif);
    result.notes.prepend(QStringLiteral("Container: %1").arg(info.toString()));
    if (!container.version.isEmpty())
        result.notes.insert(1, QStringLiteral("Versão: %1").arg(container.version));
    result.notes << QStringLiteral("Arquivo: %1").arg(QFileInfo(path).fileName());
    return result;
}
