#include "jsonio.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

QJsonObject noteToJson(const Note &note) {
    QJsonObject o;
    o[QStringLiteral("string")] = note.string;
    o[QStringLiteral("fret")] = note.fret;
    o[QStringLiteral("velocity")] = note.velocity;
    o[QStringLiteral("dead")] = note.dead;
    o[QStringLiteral("bend")] = note.bend;
    o[QStringLiteral("slide")] = note.slide;
    o[QStringLiteral("hammer")] = note.hammer;
    o[QStringLiteral("vibrato")] = note.vibrato;
    return o;
}

Note noteFromJson(const QJsonObject &o) {
    Note n;
    n.string = o.value(QStringLiteral("string")).toInt();
    n.fret = o.value(QStringLiteral("fret")).toInt(-1);
    n.velocity = o.value(QStringLiteral("velocity")).toInt(96);
    n.dead = o.value(QStringLiteral("dead")).toBool();
    n.bend = o.value(QStringLiteral("bend")).toBool();
    n.slide = o.value(QStringLiteral("slide")).toBool();
    n.hammer = o.value(QStringLiteral("hammer")).toBool();
    n.vibrato = o.value(QStringLiteral("vibrato")).toBool();
    return n;
}

} // namespace

ScoreIO::Result JsonIO::read(const QByteArray &data) {
    ScoreIO::Result result;
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        result.notes << QStringLiteral("JSON inválido: %1").arg(error.errorString());
        return result;
    }

    const QJsonObject root = doc.object();
    Score score;
    score.title = root.value(QStringLiteral("title")).toString();
    score.subtitle = root.value(QStringLiteral("subtitle")).toString();
    score.artist = root.value(QStringLiteral("artist")).toString();
    score.composer = root.value(QStringLiteral("composer")).toString();

    const QJsonArray trackArray = root.value(QStringLiteral("tracks")).toArray();
    for (const QJsonValue &tv : trackArray) {
        const QJsonObject to = tv.toObject();
        Track track;
        track.name = to.value(QStringLiteral("name")).toString();
        for (const QJsonValue &pitch : to.value(QStringLiteral("tuning")).toArray())
            track.tuning.push_back(pitch.toInt());
        if (track.tuning.isEmpty())
            track.tuning = {64, 59, 55, 50, 45, 40};

        for (const QJsonValue &mv : to.value(QStringLiteral("measures")).toArray()) {
            const QJsonObject mo = mv.toObject();
            Measure measure;
            measure.number = mo.value(QStringLiteral("number")).toInt(1);
            measure.numerator = mo.value(QStringLiteral("numerator")).toInt(4);
            measure.denominator = mo.value(QStringLiteral("denominator")).toInt(4);
            for (const QJsonValue &bv : mo.value(QStringLiteral("beats")).toArray()) {
                const QJsonObject bo = bv.toObject();
                Beat beat;
                beat.startTime = bo.value(QStringLiteral("startTime")).toDouble();
                beat.duration = bo.value(QStringLiteral("duration")).toDouble(1.0);
                beat.rest = bo.value(QStringLiteral("rest")).toBool();
                for (const QJsonValue &nv : bo.value(QStringLiteral("notes")).toArray())
                    beat.notes.push_back(noteFromJson(nv.toObject()));
                measure.beats.push_back(beat);
            }
            track.measures.push_back(measure);
        }
        score.tracks.push_back(track);
    }
    result.score = score;
    result.notes << QStringLiteral("JSON carregado: %1 faixa(s)")
                     .arg(score.tracks.size());
    return result;
}

QByteArray JsonIO::write(const Score &score) {
    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("guitarbro");
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("title")] = score.title;
    root[QStringLiteral("subtitle")] = score.subtitle;
    root[QStringLiteral("artist")] = score.artist;
    root[QStringLiteral("composer")] = score.composer;

    QJsonArray tracks;
    for (const Track &track : score.tracks) {
        QJsonObject to;
        to[QStringLiteral("name")] = track.name;
        QJsonArray tuning;
        for (int pitch : track.tuning)
            tuning.push_back(pitch);
        to[QStringLiteral("tuning")] = tuning;

        QJsonArray measures;
        for (const Measure &measure : track.measures) {
            QJsonObject mo;
            mo[QStringLiteral("number")] = measure.number;
            mo[QStringLiteral("numerator")] = measure.numerator;
            mo[QStringLiteral("denominator")] = measure.denominator;
            QJsonArray beats;
            for (const Beat &beat : measure.beats) {
                QJsonObject bo;
                bo[QStringLiteral("startTime")] = beat.startTime;
                bo[QStringLiteral("duration")] = beat.duration;
                bo[QStringLiteral("rest")] = beat.rest;
                QJsonArray notes;
                for (const Note &note : beat.notes)
                    notes.push_back(noteToJson(note));
                bo[QStringLiteral("notes")] = notes;
                beats.push_back(bo);
            }
            mo[QStringLiteral("beats")] = beats;
            measures.push_back(mo);
        }
        to[QStringLiteral("measures")] = measures;
        tracks.push_back(to);
    }
    root[QStringLiteral("tracks")] = tracks;
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}
