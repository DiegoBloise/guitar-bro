#include "asciitabio.h"

#include <QRegularExpression>
#include <QStringList>

namespace {

QString padded(const QString &text, int width) {
    QString out = text;
    while (out.size() < width)
        out.prepend(QChar::Space);
    return out;
}

} // namespace

ScoreIO::Result AsciiTabIO::read(const QString &text) {
    ScoreIO::Result result;
    const QStringList lines = text.split('\n');
    Track track;
    track.name = QStringLiteral("Tab ASCII");
    track.tuning = {64, 59, 55, 50, 45, 40};

    Measure measure;
    measure.number = 1;
    int beatIndex = 0;
    int maxSlots = 0;
    for (const QString &raw : lines) {
        QString line = raw;
        while (line.endsWith(QChar::Space) || line.endsWith('\r'))
            line.chop(1);
        if (line.isEmpty() || line.startsWith('-') || line.startsWith('|'))
            continue;

        const QStringList fields = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                              Qt::SkipEmptyParts);
        if (fields.size() < 2)
            continue;

        bool ok = false;
        QString firstField = fields.first();
        firstField.remove('|');
        const int string = firstField.toInt(&ok);
        if (!ok || string < 0 || string >= track.tuning.size())
            continue;

        for (int i = 1; i < fields.size(); ++i) {
            QString token = fields[i];
            token.remove('|');
            if (token.isEmpty() || token == QStringLiteral("-"))
                continue;
            bool fretOk = false;
            const int fret = token.toInt(&fretOk);
            if (!fretOk)
                continue;
            while (measure.beats.size() <= i - 1)
                measure.beats.push_back(Beat());
            Beat &beat = measure.beats[i - 1];
            beat.startTime = i - 1;
            beat.duration = 1.0;
            beat.notes.push_back(Note{string, fret});
            maxSlots = qMax(maxSlots, i - 1);
        }
        ++beatIndex;
    }
    Q_UNUSED(beatIndex)
    if (!measure.beats.isEmpty())
        track.measures.push_back(measure);
    if (!track.measures.isEmpty())
        result.score.tracks.push_back(track);
    result.notes << QStringLiteral("ASCII tab carregado: %1 casa(s)")
                     .arg(maxSlots + 1);
    return result;
}

QByteArray AsciiTabIO::write(const Score &score) {
    QStringList out;
    out << score.title << QString();

    for (const Track &track : score.tracks) {
        out << track.name;
        for (int mi = 0; mi < track.measures.size(); ++mi) {
            const Measure &measure = track.measures[mi];
            const int slotCount = qMax(1, static_cast<int>(measure.beats.size()));
            out << QStringLiteral("Measure %1").arg(mi + 1);
            for (int s = 0; s < track.strings(); ++s) {
                QString line = QStringLiteral("%1 |").arg(s).rightJustified(2);
                for (int b = 0; b < slotCount; ++b) {
                    QString token = QStringLiteral("-");
                    if (b < measure.beats.size() && !measure.beats[b].rest) {
                        for (const Note &note : measure.beats[b].notes) {
                            if (note.string == s) {
                                token = QString::number(note.fret);
                                break;
                            }
                        }
                    }
                    line += padded(token, 4);
                }
                out << line + QStringLiteral(" |");
            }
            out << QString();
        }
    }
    return out.join('\n').toUtf8();
}
