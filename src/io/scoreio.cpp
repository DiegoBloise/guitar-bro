#include "scoreio.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include "asciitabio.h"
#include "gpxreader.h"
#include "jsonio.h"
#include "midio.h"
#include "musicxmlio.h"

namespace ScoreIO {

namespace {

bool looksLikeGpx(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray head = f.read(8);
    if (head.size() != 8)
        return false;
    return head.startsWith("BCFS") || head.startsWith("BCFZ");
}

bool looksLikeMusicXml(const QByteArray &head) {
    const QByteArray trimmed = head.trimmed();
    return trimmed.startsWith("<?xml") || trimmed.startsWith("<score-partwise") ||
           trimmed.startsWith("<score-timewise") || trimmed.contains("<score-partwise") ||
           trimmed.contains("<score-timewise");
}

} // namespace

Result readFile(const QString &path) {
    Result result;
    const QString suffix = QFileInfo(path).suffix().toLower();

    if (suffix == QStringLiteral("gpx") || suffix == QStringLiteral("gp") ||
        looksLikeGpx(path)) {
        GpxReader reader;
        return reader.read(path);
    }

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        result.notes << QStringLiteral("Não foi possível abrir o arquivo");
        return result;
    }
    const QByteArray data = f.readAll();

    if (suffix == QStringLiteral("gp3") || suffix == QStringLiteral("gp4") ||
        suffix == QStringLiteral("gp5") || suffix == QStringLiteral("gpf")) {
        result.notes << QStringLiteral("Formato %1 detectado; adaptador ainda não implementado")
                         .arg(suffix.toUpper());
        return result;
    }

    if (suffix == QStringLiteral("json") ||
        data.trimmed().startsWith('{')) {
        return JsonIO::read(data);
    }
    if (suffix == QStringLiteral("mid") || suffix == QStringLiteral("midi") ||
        data.startsWith("MThd")) {
        return MidiIO::read(data);
    }
    if (suffix == QStringLiteral("xml") || suffix == QStringLiteral("musicxml") ||
        looksLikeMusicXml(data.left(4096))) {
        return MusicXmlIO::read(data);
    }
    if (suffix == QStringLiteral("txt") || suffix == QStringLiteral("tab")) {
        return AsciiTabIO::read(QString::fromUtf8(data));
    }

    result.notes << QStringLiteral("Formato não reconhecido ou ainda sem suporte: %1").arg(suffix);
    return result;
}

bool writeFile(const QString &path, const Score &score) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    QByteArray data;
    if (suffix == QStringLiteral("json"))
        data = JsonIO::write(score);
    else if (suffix == QStringLiteral("xml") || suffix == QStringLiteral("musicxml"))
        data = MusicXmlIO::write(score);
    else if (suffix == QStringLiteral("mid") || suffix == QStringLiteral("midi"))
        data = MidiIO::write(score);
    else if (suffix == QStringLiteral("txt") || suffix == QStringLiteral("tab"))
        data = AsciiTabIO::write(score);
    else
        return false;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(data) == data.size();
}

BatchResult scanDirectory(const QString &folder) {
    BatchResult result;
    QDirIterator it(folder, {"*.gp", "*.gpx", "*.gp3", "*.gp4", "*.gp5", "*.gpf",
                             "*.xml", "*.musicxml", "*.mid", "*.midi", "*.json",
                             "*.txt", "*.tab"},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const Result r = readFile(path);
        if (!r.score.tracks.isEmpty())
            ++result.ok;
        else
            ++result.failed;
    }
    return result;
}

bool fretForPitch(const Track &track, int midiPitch, int &string, int &fret) {
    int bestString = -1;
    int bestFret = 99;
    for (int s = 0; s < track.tuning.size(); ++s) {
        const int candidate = midiPitch - track.tuning[s];
        if (candidate >= 0 && candidate <= 36 && candidate < bestFret) {
            bestFret = candidate;
            bestString = s;
        }
    }
    if (bestString < 0)
        return false;
    string = bestString;
    fret = bestFret;
    return true;
}

Score demoScore() {
    Score score;
    score.title = QStringLiteral("Demonstração GuitarBro");
    score.artist = QStringLiteral("GuitarBro");

    Track guitar;
    guitar.name = QStringLiteral("Guitarra");
    guitar.tuning = {64, 59, 55, 50, 45, 40};

    Measure measure;
    measure.number = 1;
    const int frets[][6] = {
        {0, 1, 2, 2, 0, 0}, {3, 2, 0, 0, 0, 3},
        {5, 3, 3, 4, 0, 0}, {2, 3, 2, 0, 0, 0},
    };
    for (int b = 0; b < 4; ++b) {
        Beat beat;
        beat.startTime = b;
        beat.duration = 1;
        for (int s = 0; s < 6; ++s) {
            Note n;
            n.string = s;
            n.fret = frets[b][s];
            beat.notes.push_back(n);
        }
        measure.beats.push_back(beat);
    }
    guitar.measures.push_back(measure);
    score.tracks.push_back(guitar);
    return score;
}

} // namespace ScoreIO
