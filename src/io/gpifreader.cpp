#include "gpifreader.h"

#include <QDomDocument>
#include <QDomElement>
#include <QHash>
#include <QRegularExpression>
#include <QStringList>
#include <cmath>

namespace {

int attrInt(const QDomElement &e, const QString &name, int fallback = -1) {
    bool ok = false;
    const int value = e.attribute(name).toInt(&ok);
    return ok ? value : fallback;
}

QVector<int> intList(const QString &text) {
    QVector<int> result;
    for (const QString &part : text.split(QRegularExpression(QStringLiteral("\\s+")),
                                          Qt::SkipEmptyParts)) {
        bool ok = false;
        const int v = part.toInt(&ok);
        if (ok)
            result.push_back(v);
    }
    return result;
}

QString childText(const QDomElement &parent, const QString &tag) {
    const QDomElement e = parent.firstChildElement(tag);
    return e.isNull() ? QString() : e.text().trimmed();
}

QDomElement child(const QDomElement &parent, const QString &tag) {
    return parent.firstChildElement(tag);
}

// GPIF stores some values as <Property name="..."><Value>...</Value></Property>.
QString propertyText(const QDomElement &parent, const QString &name) {
    QDomElement p = parent.firstChildElement(QStringLiteral("Property"));
    while (!p.isNull()) {
        if (p.attribute(QStringLiteral("name")) == name)
            return p.text().trimmed();
        p = p.nextSiblingElement(QStringLiteral("Property"));
    }
    return {};
}

double rhythmDuration(const QDomElement &rhythm) {
    const QString value = childText(rhythm, QStringLiteral("NoteValue"));
    double beats = 1.0;
    if (value == QStringLiteral("Whole")) beats = 4.0;
    else if (value == QStringLiteral("Half")) beats = 2.0;
    else if (value == QStringLiteral("Quarter")) beats = 1.0;
    else if (value == QStringLiteral("Eighth") || value == QStringLiteral("8th")) beats = 0.5;
    else if (value == QStringLiteral("16th")) beats = 0.25;
    else if (value == QStringLiteral("32nd")) beats = 0.125;
    else if (value == QStringLiteral("64th")) beats = 0.0625;

    const QDomElement dot = rhythm.firstChildElement(QStringLiteral("AugmentationDot"));
    if (!dot.isNull()) {
        const int count = qMax(1, attrInt(dot, QStringLiteral("count"), 1));
        beats *= 2.0 - std::pow(0.5, count);
    }
    const QDomElement tuplet = rhythm.firstChildElement(QStringLiteral("PrimaryTuplet"));
    if (!tuplet.isNull()) {
        const int num = attrInt(tuplet, QStringLiteral("num"), 1);
        const int den = attrInt(tuplet, QStringLiteral("den"), 1);
        if (num > 0)
            beats *= static_cast<double>(den) / num;
    }
    return beats;
}

QHash<int, QDomElement> elementIndex(const QDomElement &container,
                                     const QString &childTag) {
    QHash<int, QDomElement> index;
    if (container.isNull())
        return index;
    QDomElement e = container.firstChildElement(childTag);
    while (!e.isNull()) {
        const int id = attrInt(e, QStringLiteral("id"), -1);
        if (id >= 0)
            index.insert(id, e);
        e = e.nextSiblingElement(childTag);
    }
    return index;
}

} // namespace

ScoreIO::Result GpifReader::read(const QByteArray &xml) const {
    ScoreIO::Result result;

    QDomDocument doc;
    QString errorMsg;
    int errorLine = 0, errorColumn = 0;
    if (!doc.setContent(xml, &errorMsg, &errorLine, &errorColumn)) {
        result.notes << QStringLiteral("XML inválido: %1 (linha %2)")
                         .arg(errorMsg).arg(errorLine);
        return result;
    }

    const QDomElement root = doc.documentElement();
    const QDomElement scoreEl = child(root, QStringLiteral("Score"));
    if (!scoreEl.isNull()) {
        result.score.title = childText(scoreEl, QStringLiteral("Title"));
        result.score.subtitle = childText(scoreEl, QStringLiteral("SubTitle"));
        result.score.artist = childText(scoreEl, QStringLiteral("Artist"));
        result.score.composer = childText(scoreEl, QStringLiteral("Music"));
        if (result.score.composer.isEmpty())
            result.score.composer = childText(scoreEl, QStringLiteral("WordsAndMusic"));
    }

    // Tabelas de IDs usadas pelo formato GPIF.
    const auto rhythms = elementIndex(child(root, QStringLiteral("Rhythms")), QStringLiteral("Rhythm"));
    const auto notes = elementIndex(child(root, QStringLiteral("Notes")), QStringLiteral("Note"));
    const auto beats = elementIndex(child(root, QStringLiteral("Beats")), QStringLiteral("Beat"));
    const auto voices = elementIndex(child(root, QStringLiteral("Voices")), QStringLiteral("Voice"));
    const auto bars = elementIndex(child(root, QStringLiteral("Bars")), QStringLiteral("Bar"));

    QHash<int, double> rhythmBeats;
    for (auto it = rhythms.cbegin(); it != rhythms.cend(); ++it)
        rhythmBeats.insert(it.key(), rhythmDuration(it.value()));

    struct ParsedNote { int string = 0; int fret = -1; };
    QHash<int, ParsedNote> parsedNotes;
    for (auto it = notes.cbegin(); it != notes.cend(); ++it) {
        const QDomElement props = child(it.value(), QStringLiteral("Properties"));
        ParsedNote n;
        n.string = attrInt(child(props, QStringLiteral("String")), QStringLiteral("value"),
                           propertyText(props, QStringLiteral("String")).toInt());
        n.fret = attrInt(child(props, QStringLiteral("Fret")), QStringLiteral("value"),
                         propertyText(props, QStringLiteral("Fret")).toInt());
        parsedNotes.insert(it.key(), n);
    }

    QHash<int, Beat> parsedBeats;
    for (auto it = beats.cbegin(); it != beats.cend(); ++it) {
        Beat beat;
        const int rhythmRef = attrInt(child(it.value(), QStringLiteral("Rhythm")),
                                      QStringLiteral("ref"), 0);
        beat.duration = rhythmBeats.value(rhythmRef, 1.0);
        for (int id : intList(childText(it.value(), QStringLiteral("Notes")))) {
            const ParsedNote n = parsedNotes.value(id);
            if (n.fret >= 0)
                beat.notes.push_back(Note{n.string, n.fret});
        }
        beat.rest = beat.notes.isEmpty() && !childText(it.value(), QStringLiteral("Notes")).isEmpty();
        parsedBeats.insert(it.key(), beat);
    }

    // Compassos mestres mantêm a ordem e a fórmula de compasso.
    struct MasterBar { QVector<int> barIds; int numerator = 4; int denominator = 4; };
    QVector<MasterBar> masterBars;
    QDomElement mb = child(root, QStringLiteral("MasterBars")).firstChildElement(QStringLiteral("MasterBar"));
    while (!mb.isNull()) {
        MasterBar bar;
        bar.barIds = intList(childText(mb, QStringLiteral("Bars")));
        const QStringList time = childText(mb, QStringLiteral("Time")).split('/');
        if (time.size() == 2) {
            bar.numerator = time[0].toInt();
            bar.denominator = time[1].toInt();
        }
        masterBars.push_back(bar);
        mb = mb.nextSiblingElement(QStringLiteral("MasterBar"));
    }

    const QDomElement tracksEl = child(root, QStringLiteral("Tracks"));
    QDomElement trackEl = tracksEl.firstChildElement(QStringLiteral("Track"));
    while (!trackEl.isNull()) {
        Track track;
        track.name = childText(trackEl, QStringLiteral("Name"));
        if (track.name.isEmpty())
            track.name = QStringLiteral("Faixa %1").arg(attrInt(trackEl, QStringLiteral("id"), 0));

        const QDomElement tuningProperty = child(child(trackEl, QStringLiteral("Properties")),
                                                 QStringLiteral("Property"));
        QDomElement p = child(child(trackEl, QStringLiteral("Properties")), QStringLiteral("Property"));
        while (!p.isNull()) {
            if (p.attribute(QStringLiteral("name")) == QStringLiteral("Tuning")) {
                const QVector<int> pitches = intList(propertyText(p, QStringLiteral("Tuning")));
                if (!pitches.isEmpty())
                    track.tuning = pitches;
                else
                    track.tuning = intList(childText(p, QStringLiteral("Pitches")));
            }
            p = p.nextSiblingElement(QStringLiteral("Property"));
        }
        if (track.tuning.isEmpty())
            track.tuning = {64, 59, 55, 50, 45, 40};
        (void)tuningProperty;

        double startTime = 0.0;
        for (const MasterBar &master : masterBars) {
            Measure measure;
            measure.numerator = master.numerator;
            measure.denominator = master.denominator;
            for (int barId : master.barIds) {
                const QDomElement barEl = bars.value(barId);
                if (barEl.isNull())
                    continue;
                for (int voiceId : intList(childText(barEl, QStringLiteral("Voices")))) {
                    if (voiceId < 0)
                        continue;
                    const QDomElement voiceEl = voices.value(voiceId);
                    if (voiceEl.isNull())
                        continue;
                    for (int beatId : intList(childText(voiceEl, QStringLiteral("Beats")))) {
                        Beat beat = parsedBeats.value(beatId);
                        if (beat.duration <= 0)
                            beat.duration = 1.0;
                        beat.startTime = startTime;
                        startTime += beat.duration;
                        measure.beats.push_back(beat);
                    }
                    break; // primeiro voice é a tablatura principal
                }
            }
            measure.number = track.measures.size() + 1;
            track.measures.push_back(measure);
        }

        if (!track.measures.isEmpty())
            result.score.tracks.push_back(track);
        trackEl = trackEl.nextSiblingElement(QStringLiteral("Track"));
    }

    result.notes << QStringLiteral("GPIF carregado: %1 faixa(s)")
                     .arg(result.score.tracks.size());
    return result;
}
