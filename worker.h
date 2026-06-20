#ifndef WORKER_H
#define WORKER_H

#include <QObject>
#include <QMutex>
#include <QWaitCondition>

class Worker : public QObject
{
    Q_OBJECT
public:
    explicit Worker(QObject *parent = nullptr);

    // Метод для передачи настроек из главного окна
    void setSettings(const QString &inDir, const QString &outDir,
                     const QString &mask, bool delInput,
                     int conflictMode, const QByteArray &xorKey);

public slots:
    void doWork();       // Запуск обработки
    void pauseWork();    // Пауза
    void resumeWork();   // Возобновление
    void stopWork();     // Полная остановка

signals:
    void logMessage(const QString &msg);
    void progress(int percent);
    void finished();

private:
    QString m_inDir, m_outDir, m_mask;
    bool m_delInput;
    int m_conflictMode; // 0 - перезапись, 1 - счетчик
    QByteArray m_xorKey;

    QMutex m_mutex;
    QWaitCondition m_pauseCondition;
    bool m_isPaused;
    bool m_isStopped;
};

#endif // WORKER_H