#pragma once

#include <QObject>
#include <QVariantList>
#include <QVector>

class PlayerController;

class LyricsController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList lines READ lines NOTIFY linesChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString plainText READ plainText NOTIFY linesChanged)

public:
    explicit LyricsController(PlayerController *player, QObject *parent = nullptr);

    Q_INVOKABLE void loadLrc(const QString &lrc);
    Q_INVOKABLE void loadDemo();

    QVariantList lines() const;
    int currentIndex() const;
    QString plainText() const;

signals:
    void linesChanged();
    void currentIndexChanged();

private slots:
    void onPositionChanged();

private:
    PlayerController *m_player = nullptr;
    QVariantList m_lines;
    QVector<qint64> m_times;
    int m_currentIndex = -1;
};
