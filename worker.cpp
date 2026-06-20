#include "worker.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>

Worker::Worker(QObject *parent)
    : QObject(parent), m_isPaused(false), m_isStopped(false) {}

void Worker::setSettings(const QString &inDir, const QString &outDir,
                         const QString &mask, bool delInput,
                         int conflictMode, const QByteArray &xorKey)
{
    m_inDir = inDir;
    m_outDir = outDir;
    m_mask = mask;
    m_delInput = delInput;
    m_conflictMode = conflictMode;
    m_xorKey = xorKey;
}

void Worker::doWork()
{
    m_isStopped = false;
    m_isPaused = false;

    QDir dir(m_inDir);
    QFileInfoList files = dir.entryInfoList({m_mask}, QDir::Files);

    if (!dir.exists()){
        emit logMessage("Ошибка! Папка"+ m_inDir + " не существует");
        emit finished();
        return;
    }

    if (files.isEmpty()) {
        emit logMessage("Файлы не найдены.");
        emit finished();
        return;
    }

    emit logMessage(QString("Найдено файлов: %1").arg(files.size()));

    for (const QFileInfo &file : files) {
        // 1. Проверка остановки
        QMutexLocker locker(&m_mutex);
        if (m_isStopped) {
            emit logMessage("Работа остановлена.");
            emit finished();
            return;
        }

        // 2. Проверка паузы
        while (m_isPaused && !m_isStopped) {
            emit logMessage("Обработка на паузе...");
            m_pauseCondition.wait(&m_mutex); // Поток "засыпает" и не грузит процессор
        }
        locker.unlock(); // Освобождаем мьютекс на время тяжелой работы

        // Формируем имя выходного файла
        QString outPath = m_outDir + "/" + file.fileName();
        if (m_conflictMode == 1) { // Режим со счетчиком
            int counter = 1;
            QFileInfo fi(outPath);
            while (QFile::exists(outPath)) {
                outPath = QString("%1/%2(%3).%4").arg(fi.absolutePath(), fi.completeBaseName(), QString::number(counter++),fi.suffix());
            }
        }

        emit logMessage("Обработка: " + file.fileName());

        // Обработка файла чанками по 1 МБ
        QFile inFile(file.absoluteFilePath());
        QFile outFile(outPath);

        if (inFile.open(QIODevice::ReadOnly) && outFile.open(QIODevice::WriteOnly)) {
            qint64 totalSize = inFile.size();
            qint64 processedSize = 0;
            const qint64 chunkSize = 1024 * 1024; // 1 МБ

            while (!inFile.atEnd()) {
                // Проверяем флаги внутри цикла чтения, чтобы можно было поставить на паузу
                {
                    QMutexLocker lockerInner(&m_mutex);
                    while (m_isPaused && !m_isStopped) {
                        m_pauseCondition.wait(&m_mutex);
                    }
                    if (m_isStopped) {
                        inFile.close();
                        outFile.close();
                        outFile.remove(); // Удаляем недописанный файл
                        emit logMessage("Остановлено пользователем.");
                        emit finished();
                        return;
                    }
                }

                QByteArray chunk = inFile.read(chunkSize);
                if (chunk.isEmpty()) break;

                // XOR модификация
                char *data = chunk.data();
                for (int i = 0; i < chunk.size(); ++i) {
                    data[i] ^= m_xorKey[i % 8]; // Ключ 8 байт, зацикливаем его
                }

                outFile.write(chunk);
                processedSize += chunk.size();

                // Отправляем прогресс в %
                emit progress((processedSize * 100) / totalSize);

                // Небольшая задержка, чтобы не блокировать систему полностью
                QThread::msleep(1);
            }
            inFile.close();
            outFile.close();

            if (m_delInput && !m_isStopped) {
                inFile.remove();
            }
        } else {
            emit logMessage("Ошибка доступа к файлу: " + file.fileName());
        }
    }

    emit logMessage("Готово!");
    emit finished();
}

void Worker::pauseWork() {
    QMutexLocker locker(&m_mutex);
    m_isPaused = true;
}

void Worker::resumeWork() {
    QMutexLocker locker(&m_mutex);
    m_isPaused = false;
    m_pauseCondition.wakeAll(); // Будим спящий поток
}

void Worker::stopWork() {
    QMutexLocker locker(&m_mutex);
    m_isStopped = true;
    m_isPaused = false;
    m_pauseCondition.wakeAll(); // Будим, чтобы он увидел флаг m_isStopped и вышел
}