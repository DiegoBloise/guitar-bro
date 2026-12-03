#pragma once

#include <QWidget>

#include "model/score.h"

class TabWidget : public QWidget {
    Q_OBJECT

public:
    explicit TabWidget(QWidget *parent = nullptr);

    void setScore(const Score &score);
    const Score &score() const { return m_score; }

protected:
    QSize sizeHint() const override;
    void paintEvent(QPaintEvent *event) override;

private:
    Score m_score;
};
