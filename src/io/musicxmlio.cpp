#include "musicxmlio.h"

#include <QDomDocument>
#include <QDomElement>
#include <QHash>
#include <QStringList>

#include "scoreio.h"

namespace {

int midiPitch(const QDomElement &pitch) {
    const QString step = pitch.firstChildElement(QStringLiteral("step")).text().trimmed();
    const QString alterText = pitch.firstChildElement(QStringLiteral("alter")).text().trimmed();
    const QString octaveText = pitch.firstChildElement(QStringLiteral("octave")).text().trimmed();
    bool ok = false;
    const int octave = octaveText.toInt(&ok);
    if (!ok || step.isEmpty())
        return -1;
    static const QHash<QString, int> steps = {
        {QStringLiteral("C"), 0}, {QStringLiteral("D"), 2}, {QStringLiteral("E"), 4},
        {QStringLiteral("F"), 5}, {QStringLiteral("G"), 7}, {QStringLiteral("A"), 9},
        {QStringLiteral("B"), 11},
    };
    const int alter = alterText.toInt();
    return (octave + 1) * 12 + steps.value(step, 0) + alter;
}

QString pitchName(int midi) {
    static const QStringList names = {
        QStringLiteral("C"), QStringLiteral("C#"), QStringLiteral("D"), QStringLiteral("D#"),
        QStringLiteral("E"), QStringLiteral("F"), QStringLiteral("F#"), QStringLiteral("G"),
        QStringLiteral("G#"), QStringLiteral("A"), QStringLiteral("A#"), QStringLiteral("B"),
    };
    return names[(midi % 12 + 12) % 12] + QString::number(midi / 12 - 1);
}

double typeDuration(const QString &type) {
    if (type == QStringLiteral("whole")) return 4.0;
    if (type == QStringLiteral("half")) return 2.0;
    if (type == QStringLiteral("quarter")) return 1.0;
    if (type == QStringLiteral("eighth")) return 0.5;
    if (type == QStringLiteral("16th")) return 0.25;
    if (type == QStringLiteral("32nd")) return 0.125;
    return 1.0;
}

} // namespace

ScoreIO::Result MusicXmlIO::read(const QByteArray &data) {
    ScoreIO::Result result;
    QDomDocument doc;
    QString errorMsg;
    int line = 0, column = 0;
    if (!doc.setContent(data, &errorMsg, &line, &column)) {
        result.notes << QStringLiteral("MusicXML inválido: %1").arg(errorMsg);
        return result;
    }

    const QDomElement root = doc.documentElement();
    result.score.title = root.firstChildElement(QStringLiteral("work"))
                             .firstChildElement(QStringLiteral("work-title")).text();
    if (result.score.title.isEmpty())
        result.score.title = root.firstChildElement(QStringLiteral("movement-title")).text();
    result.score.artist = root.firstChildElement(QStringLiteral("identification"))
                              .firstChildElement(QStringLiteral("creator")).text();

    QDomElement partEl = root.firstChildElement(QStringLiteral("part"));
    while (!partEl.isNull()) {
        Track track;
        track.name = partEl.attribute(QStringLiteral("name"), QStringLiteral("Faixa"));
        track.tuning = {64, 59, 55, 50, 45, 40};

        Measure measure;
        measure.number = 1;
        double startTime = 0.0;
        QDomElement measureEl = partEl.firstChildElement(QStringLiteral("measure"));
        while (!measureEl.isNull()) {
            measure = Measure();
            measure.number = measureEl.attribute(QStringLiteral("number")).toInt();
            if (measure.number <= 0)
                measure.number = 1;

            const QDomElement attributes = measureEl.firstChildElement(QStringLiteral("attributes"));
            const QDomElement divisionsEl = attributes.firstChildElement(QStringLiteral("divisions"));
            const int divisions = divisionsEl.text().toInt();
            const int effectiveDivisions = divisions > 0 ? divisions : 1;
            const QDomElement timeEl = attributes.firstChildElement(QStringLiteral("time"));
            measure.numerator = timeEl.firstChildElement(QStringLiteral("beats")).text().toInt();
            measure.denominator = timeEl.firstChildElement(QStringLiteral("beat-type")).text().toInt();
            if (measure.numerator <= 0) measure.numerator = 4;
            if (measure.denominator <= 0) measure.denominator = 4;

            QDomElement noteEl = measureEl.firstChildElement(QStringLiteral("note"));
            bool isChord = false;
            while (!noteEl.isNull()) {
                isChord = !noteEl.firstChildElement(QStringLiteral("chord")).isNull();
                Beat beat;
                beat.startTime = startTime;
                const int ticks = noteEl.firstChildElement(QStringLiteral("duration")).text().toInt();
                beat.duration = ticks > 0
                                    ? static_cast<double>(ticks) * 4.0 / (effectiveDivisions * measure.denominator)
                                    : typeDuration(noteEl.firstChildElement(QStringLiteral("type")).text());
                if (beat.duration <= 0)
                    beat.duration = 1.0;

                const QDomElement pitchEl = noteEl.firstChildElement(QStringLiteral("pitch"));
                if (!pitchEl.isNull()) {
                    const int midi = midiPitch(pitchEl);
                    int string = 0, fret = 0;
                    if (ScoreIO::fretForPitch(track, midi, string, fret))
                        beat.notes.push_back(Note{string, fret});
                } else {
                    beat.rest = true;
                }
                if (isChord && !measure.beats.isEmpty()) {
                    Beat &previous = measure.beats.last();
                    for (const Note &note : beat.notes)
                        previous.notes.push_back(note);
                    previous.rest = false;
                } else {
                    measure.beats.push_back(beat);
                    startTime += beat.duration;
                }
                noteEl = noteEl.nextSiblingElement(QStringLiteral("note"));
            }
            if (!measure.beats.isEmpty())
                track.measures.push_back(measure);
            measureEl = measureEl.nextSiblingElement(QStringLiteral("measure"));
        }

        if (!track.measures.isEmpty())
            result.score.tracks.push_back(track);
        partEl = partEl.nextSiblingElement(QStringLiteral("part"));
    }
    int beatCount = 0;
    for (const Track &track : result.score.tracks)
        for (const Measure &m : track.measures)
            beatCount += static_cast<int>(m.beats.size());
    result.notes << QStringLiteral("MusicXML carregado: %1 faixa(s), %2 tempos")
                     .arg(result.score.tracks.size()).arg(beatCount);
    return result;
}

QByteArray MusicXmlIO::write(const Score &score) {
    QDomDocument doc;
    QDomElement root = doc.createElement(QStringLiteral("score-partwise"));
    root.setAttribute(QStringLiteral("version"), QStringLiteral("4.0"));
    doc.appendChild(root);

    QDomElement work = doc.createElement(QStringLiteral("work"));
    QDomElement title = doc.createElement(QStringLiteral("work-title"));
    title.appendChild(doc.createTextNode(score.title));
    work.appendChild(title);
    root.appendChild(work);

    QDomElement partList = doc.createElement(QStringLiteral("part-list"));
    for (int i = 0; i < score.tracks.size(); ++i) {
        QDomElement scorePart = doc.createElement(QStringLiteral("score-part"));
        scorePart.setAttribute(QStringLiteral("id"), QStringLiteral("P%1").arg(i));
        QDomElement partName = doc.createElement(QStringLiteral("part-name"));
        partName.appendChild(doc.createTextNode(score.tracks[i].name));
        scorePart.appendChild(partName);
        partList.appendChild(scorePart);
    }
    root.appendChild(partList);

    for (int i = 0; i < score.tracks.size(); ++i) {
        const Track &track = score.tracks[i];
        QDomElement part = doc.createElement(QStringLiteral("part"));
        part.setAttribute(QStringLiteral("id"), QStringLiteral("P%1").arg(i));
        for (int mi = 0; mi < track.measures.size(); ++mi) {
            const Measure &measure = track.measures[mi];
            QDomElement m = doc.createElement(QStringLiteral("measure"));
            m.setAttribute(QStringLiteral("number"), QString::number(mi + 1));
            if (mi == 0) {
                QDomElement attributes = doc.createElement(QStringLiteral("attributes"));
                QDomElement divisions = doc.createElement(QStringLiteral("divisions"));
                divisions.appendChild(doc.createTextNode(QStringLiteral("480")));
                QDomElement key = doc.createElement(QStringLiteral("key"));
                QDomElement fifths = doc.createElement(QStringLiteral("fifths"));
                fifths.appendChild(doc.createTextNode(QStringLiteral("0")));
                key.appendChild(fifths);
                QDomElement time = doc.createElement(QStringLiteral("time"));
                QDomElement beats = doc.createElement(QStringLiteral("beats"));
                beats.appendChild(doc.createTextNode(QString::number(measure.numerator)));
                QDomElement beatType = doc.createElement(QStringLiteral("beat-type"));
                beatType.appendChild(doc.createTextNode(QString::number(measure.denominator)));
                time.appendChild(beats);
                time.appendChild(beatType);
                attributes.appendChild(divisions);
                attributes.appendChild(key);
                attributes.appendChild(time);
                m.appendChild(attributes);
            }

            for (const Beat &beat : measure.beats) {
                const int noteCount = beat.rest || beat.notes.isEmpty()
                                          ? 1
                                          : static_cast<int>(beat.notes.size());
                for (int ni = 0; ni < noteCount; ++ni) {
                    QDomElement n = doc.createElement(QStringLiteral("note"));
                    if (ni > 0)
                        n.appendChild(doc.createElement(QStringLiteral("chord")));
                    if (beat.rest || beat.notes.isEmpty()) {
                        n.appendChild(doc.createElement(QStringLiteral("rest")));
                    } else {
                        const Note &note = beat.notes[ni];
                        const int midi = note.string < track.tuning.size()
                                             ? track.tuning[note.string] + note.fret
                                             : 60 + note.fret;
                        QDomElement pitch = doc.createElement(QStringLiteral("pitch"));
                        const QString name = pitchName(midi);
                        QDomElement step = doc.createElement(QStringLiteral("step"));
                        step.appendChild(doc.createTextNode(name.left(1)));
                        QDomElement alter = doc.createElement(QStringLiteral("alter"));
                        alter.appendChild(doc.createTextNode(name.contains('#') ? QStringLiteral("1") : QStringLiteral("0")));
                        QDomElement octave = doc.createElement(QStringLiteral("octave"));
                        octave.appendChild(doc.createTextNode(QString::number(midi / 12 - 1)));
                        pitch.appendChild(step);
                        pitch.appendChild(alter);
                        pitch.appendChild(octave);
                        n.appendChild(pitch);
                    }
                    QDomElement duration = doc.createElement(QStringLiteral("duration"));
                    duration.appendChild(doc.createTextNode(
                        QString::number(qRound(beat.duration * 480.0))));
                    n.appendChild(duration);
                    m.appendChild(n);
                }
            }
            part.appendChild(m);
        }
        root.appendChild(part);
    }
    return doc.toString(2).toUtf8();
}
