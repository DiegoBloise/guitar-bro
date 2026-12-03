#pragma once

#include <QMainWindow>

#include "model/score.h"

class QLabel;
class QProgressBar;
class TabWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void newScore();
    void openScore();
    void saveScore();
    void exportScore();
    void scanFolder();
    void showAbout();
    void onBatchProgress(int done);
    void onBatchFinished(int ok, int failed);

private:
    void createActions();
    void loadScore(const QString &path);
    void writeScore(const QString &filter, const QString &defaultSuffix);
    void setStatus(const QString &text);

    TabWidget *m_tab = nullptr;
    Score m_score;
    QString m_currentPath;
    QLabel *m_statusLabel = nullptr;
    QProgressBar *m_progress = nullptr;
};
