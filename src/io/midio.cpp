#include "midio.h"

#include <QByteArray>
#include <QList>
#include <QStringList>

#include "scoreio.h"

namespace {

struct MidiNote {
    int pitch = 0;
    int startTick = 0;
    int lengthTicks = 1;
};

quint32 readVarLen(const QByteArray &data, int &pos) {
    quint32 value = 0;
    while (pos < data.size()) {
        const quint8 b = static_cast<quint8>(data[pos++]);
        value = (value << 7) | (b & 0x7f);
        if (!(b & 0x80))
            break;
    }
    return value;
}

void writeVarLen(QByteArray &out, quint32 value) {
    quint32 buffer = value & 0x7f;
    while ((value >>= 7) > 0) {
        buffer <<= 8;
        buffer |= ((value & 0x7f) | 0x80);
    }
    while (true) {
        out.append(static_cast<char>(buffer & 0xff));
        if (buffer & 0x80)
            buffer >>= 8;
        else
            break;
    }
}

void appendLe16(QByteArray &out, quint16 value) {
    out.append(static_cast<char>(value >> 8));
    out.append(static_cast<char>(value & 0xff));
}

void appendLe32(QByteArray &out, quint32 value) {
    appendLe16(out, static_cast<quint16>(value >> 16));
    appendLe16(out, static_cast<quint16>(value & 0xffff));
}

} // namespace

ScoreIO::Result MidiIO::read(const QByteArray &data) {
    ScoreIO::Result result;
    if (data.size() < 14 || !data.startsWith("MThd")) {
        result.notes << QStringLiteral("Não é um arquivo MIDI");
        return result;
    }

    const quint16 format = static_cast<quint8>(data[8]) * 256 + static_cast<quint8>(data[9]);
    const quint16 trackCount = static_cast<quint8>(data[10]) * 256 + static_cast<quint8>(data[11]);
    const quint16 division = static_cast<quint8>(data[12]) * 256 + static_cast<quint8>(data[13]);
    const int ticksPerQuarter = division > 0 ? division : 480;
    Q_UNUSED(format)

    int pos = 14;
    for (int t = 0; t < trackCount && pos + 8 <= data.size(); ++t) {
        if (data.mid(pos, 4) != QByteArray("MTrk"))
            break;
        const quint32 length = static_cast<quint8>(data[pos + 4]) * 16777216u +
                               static_cast<quint8>(data[pos + 5]) * 65536u +
                               static_cast<quint8>(data[pos + 6]) * 256u +
                               static_cast<quint8>(data[pos + 7]);
        const int end = qMin(pos + 8 + static_cast<int>(length), data.size());
        int p = pos + 8;
        quint32 tick = 0;
        quint8 runningStatus = 0;
        QList<MidiNote> active;
        QList<MidiNote> notes;
        while (p < end) {
            tick += readVarLen(data, p);
            if (p >= end)
                break;
            quint8 status = static_cast<quint8>(data[p]);
            if (status & 0x80) {
                ++p;
                if (status < 0xf0)
                    runningStatus = status;
            } else {
                status = runningStatus;
            }
            if (status == 0xff || status == 0xf0 || status == 0xf7) {
                if (p >= end)
                    break;
                if (status == 0xff && p < end)
                    ++p; // tipo do meta-event
                const quint32 length = readVarLen(data, p);
                p += static_cast<int>(length);
                continue;
            }
            int lengthBytes = 0;
            if ((status & 0xf0) == 0x80 || (status & 0xf0) == 0x90 ||
                (status & 0xf0) == 0xa0 || (status & 0xf0) == 0xb0 ||
                (status & 0xf0) == 0xe0)
                lengthBytes = 2;
            else if ((status & 0xf0) == 0xc0 || (status & 0xf0) == 0xd0)
                lengthBytes = 1;
            if (p + lengthBytes > end)
                break;
            const QByteArray payload = data.mid(p, lengthBytes);
            p += lengthBytes;

            if (((status & 0xf0) == 0x90 || (status & 0xf0) == 0x80) &&
                lengthBytes >= 2) {
                const int pitch = static_cast<quint8>(payload[0]);
                const int velocity = static_cast<quint8>(payload[1]);
                const bool noteOn = (status & 0xf0) == 0x90 && velocity > 0;
                if (noteOn) {
                    active.push_back({pitch, static_cast<int>(tick), 0});
                } else {
                    for (int i = active.size() - 1; i >= 0; --i) {
                        if (active[i].pitch == pitch) {
                            MidiNote n = active.takeAt(i);
                            n.lengthTicks = qMax(1, static_cast<int>(tick) - n.startTick);
                            notes.push_back(n);
                            break;
                        }
                    }
                }
            }
        }
        pos = end;
        if (notes.isEmpty())
            continue;

        Track track;
        track.name = QStringLiteral("MIDI %1").arg(t + 1);
        track.tuning = {64, 59, 55, 50, 45, 40};
        std::sort(notes.begin(), notes.end(), [](const MidiNote &a, const MidiNote &b) {
            return a.startTick < b.startTick;
        });

        Measure measure;
        measure.number = 1;
        int measureStart = 0;
        const int ticksPerMeasure = ticksPerQuarter * 4;
        for (const MidiNote &midi : notes) {
            if (midi.startTick >= measureStart + ticksPerMeasure) {
                track.measures.push_back(measure);
                measure = Measure();
                measure.number = track.measures.size() + 1;
                measureStart += ticksPerMeasure;
            }
            Beat beat;
            beat.startTime = static_cast<double>(midi.startTick - measureStart) / ticksPerQuarter;
            beat.duration = static_cast<double>(midi.lengthTicks) / ticksPerQuarter;
            int string = 0, fret = 0;
            if (ScoreIO::fretForPitch(track, midi.pitch, string, fret))
                beat.notes.push_back(Note{string, fret});
            measure.beats.push_back(beat);
        }
        if (!measure.beats.isEmpty())
            track.measures.push_back(measure);
        if (!track.measures.isEmpty())
            result.score.tracks.push_back(track);
    }

    result.notes << QStringLiteral("MIDI carregado: %1 faixa(s)")
                     .arg(result.score.tracks.size());
    return result;
}

QByteArray MidiIO::write(const Score &score) {
    QByteArray out;
    out.append("MThd", 4);
    appendLe32(out, 6);
    appendLe16(out, 1); // format 1
    appendLe16(out, static_cast<quint16>(score.tracks.size()));
    appendLe16(out, 480);

    auto writeTrack = [&out](const QByteArray &events) {
        out.append("MTrk", 4);
        appendLe32(out, static_cast<quint32>(events.size()));
        out.append(events);
    };

    QByteArray tempo;
    writeVarLen(tempo, 0);
    tempo.append(static_cast<char>(0xff));
    tempo.append(static_cast<char>(0x51));
    tempo.append(static_cast<char>(3));
    tempo.append(static_cast<char>(0x07));
    tempo.append(static_cast<char>(0xa1));
    tempo.append(static_cast<char>(0x20));
    writeVarLen(tempo, 0);
    tempo.append(static_cast<char>(0xff));
    tempo.append(static_cast<char>(0x2f));
    tempo.append(static_cast<char>(0));
    writeTrack(tempo);

    for (const Track &track : score.tracks) {
        QByteArray events;
        int lastTick = 0;
        for (const Measure &measure : track.measures) {
            for (const Beat &beat : measure.beats) {
                const int tick = qRound(beat.startTime * 480.0);
                const int endTick = tick + qMax(1, qRound(beat.duration * 480.0));
                QList<int> pitches;
                for (const Note &note : beat.notes) {
                    pitches.push_back(note.string < track.tuning.size()
                                          ? track.tuning[note.string] + note.fret
                                          : 60 + note.fret);
                }
                if (pitches.isEmpty())
                    continue;

                writeVarLen(events, static_cast<quint32>(qMax(0, tick - lastTick)));
                for (int i = 0; i < pitches.size(); ++i) {
                    events.append(static_cast<char>(0x90));
                    events.append(static_cast<char>(pitches[i] & 0x7f));
                    events.append(static_cast<char>(96));
                    if (i + 1 < pitches.size())
                        writeVarLen(events, 0);
                }
                writeVarLen(events, static_cast<quint32>(qMax(0, endTick - tick)));
                for (int i = 0; i < pitches.size(); ++i) {
                    events.append(static_cast<char>(0x80));
                    events.append(static_cast<char>(pitches[i] & 0x7f));
                    events.append(static_cast<char>(0));
                    if (i + 1 < pitches.size())
                        writeVarLen(events, 0);
                }
                lastTick = qMax(lastTick, endTick);
            }
        }
        writeVarLen(events, 0);
        events.append(static_cast<char>(0xff));
        events.append(static_cast<char>(0x2f));
        events.append(static_cast<char>(0));
        writeTrack(events);
    }
    return out;
}
