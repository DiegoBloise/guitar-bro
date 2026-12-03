#include "tabwidget.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPalette>

namespace {
constexpr int kLeftMargin = 72;
constexpr int kTopMargin = 64;
constexpr int kLineSpacing = 20;
constexpr int kMeasureWidth = 240;
constexpr int kBeatWidth = 56;
constexpr int kTrackGap = 44;
} // namespace

TabWidget::TabWidget(QWidget *parent) : QWidget(parent) {
    setBackgroundRole(QPalette::Base);
    setAutoFillBackground(true);
}

void TabWidget::setScore(const Score &score) {
    m_score = score;
    updateGeometry();
    update();
}

QSize TabWidget::sizeHint() const {
    int strings = 6;
    int measures = 1;
    if (!m_score.tracks.isEmpty()) {
        strings = m_score.tracks.first().strings();
        for (const Track &track : m_score.tracks)
            measures = qMax(measures, track.measures.size());
    }
    const int height = kTopMargin +
                       m_score.tracks.size() * (strings * kLineSpacing + kTrackGap) +
                       kTopMargin;
    return QSize(kLeftMargin + measures * kMeasureWidth + kLeftMargin, height);
}

void TabWidget::paintEvent(QPaintEvent *event) {
    QWidget::paintEvent(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    QFont font(QStringLiteral("Monospace"), 11);
    font.setBold(true);
    painter.setFont(font);
    const QFontMetrics fm(font);
    const int lineHeight = fm.height();

    int trackY = kTopMargin;
    painter.setPen(palette().color(QPalette::Text));
    QFont titleFont = font;
    titleFont.setPointSize(16);
    painter.setFont(titleFont);
    painter.drawText(kLeftMargin, 24, m_score.title);
    if (!m_score.artist.isEmpty())
        painter.drawText(kLeftMargin, 42, m_score.artist);
    painter.setFont(font);

    for (const Track &track : m_score.tracks) {
        const int strings = track.strings();
        const int trackHeight = strings * kLineSpacing;
        const int endX = kLeftMargin + qMax(1, track.measures.size()) * kMeasureWidth;

        painter.setPen(QPen(palette().color(QPalette::Mid), 1));
        for (int s = 0; s < strings; ++s) {
            const int y = trackY + s * kLineSpacing;
            painter.drawLine(kLeftMargin, y, endX, y);
        }

        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(8, trackY + trackHeight / 2, track.name);

        for (int mi = 0; mi < track.measures.size(); ++mi) {
            const int x0 = kLeftMargin + mi * kMeasureWidth;
            const int x1 = x0 + kMeasureWidth;
            painter.setPen(QPen(palette().color(QPalette::Mid), 1));
            painter.drawLine(x1, trackY - 8, x1, trackY + trackHeight + 8);

            const Measure &measure = track.measures[mi];
            for (int bi = 0; bi < measure.beats.size(); ++bi) {
                const Beat &beat = measure.beats[bi];
                const int x = x0 + kBeatWidth / 2 + bi * kBeatWidth;
                if (beat.rest) {
                    painter.drawText(x - 4, trackY + trackHeight / 2 + 4, QStringLiteral("r"));
                    continue;
                }
                for (const Note &note : beat.notes) {
                    if (note.string < 0 || note.string >= strings || note.fret < 0)
                        continue;
                    const int y = trackY + note.string * kLineSpacing;
                    const QString label = QString::number(note.fret);
                    painter.fillRect(x - fm.horizontalAdvance(label) / 2 - 2,
                                     y - lineHeight / 2,
                                     fm.horizontalAdvance(label) + 4, lineHeight,
                                     palette().color(QPalette::Base));
                    painter.drawText(x - fm.horizontalAdvance(label) / 2,
                                     y + lineHeight / 2 - 2, label);
                }
            }
        }
        trackY += trackHeight + kTrackGap;
    }
}
