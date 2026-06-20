#include "mainwindow.h"
#include "worker.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QRegularExpressionValidator>
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QCloseEvent>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_isWorking(false), m_isPaused(false)
{
    setupUI();

    // Настройка многопоточности
    m_thread = new QThread(this);
    m_worker = new Worker();
    m_worker->moveToThread(m_thread);

    // Связываем сигналы рабочего класса с интерфейсом
    connect(m_worker, &Worker::logMessage, this, &MainWindow::onLog);
    connect(m_worker, &Worker::progress, this, &MainWindow::onProgress);
    connect(m_worker, &Worker::finished, this, &MainWindow::onWorkerFinished);

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        if (!m_isWorking) startProcessing();
    });
}

MainWindow::~MainWindow() {
    if (m_thread->isRunning()) {
        m_thread->quit();
        m_thread->wait();
    }
}

void MainWindow::setupUI()
{
    QWidget *central = new QWidget(this);
    setCentralWidget(central);
    QVBoxLayout *mainLayout = new QVBoxLayout(central);

    QGroupBox *gb = new QGroupBox("Настройки");
    QFormLayout *form = new QFormLayout(gb);

    leInDir = new QLineEdit("C:/input");
    form->addRow("Входная папка:", leInDir);

    leOutDir = new QLineEdit("C:/output");
    form->addRow("Выходная папка:", leOutDir);

    leMask = new QLineEdit("*.txt");
    form->addRow("Маска файлов:", leMask);

    leHexKey = new QLineEdit("1234567890ABCDEF");
    // Разрешаем вводить только 16 hex-символов (8 байт)
    leHexKey->setValidator(new QRegularExpressionValidator(QRegularExpression("^[0-9A-Fa-f]{16}$"), this));
    form->addRow("XOR ключ (16 hex):", leHexKey);

    cbDelete = new QCheckBox("Удалять исходные файлы");
    form->addRow("Действия:", cbDelete);

    cbConflict = new QComboBox();
    cbConflict->addItems({"Перезаписывать", "Добавлять счетчик"});
    form->addRow("Совпадение имен:", cbConflict);

    cbMode = new QComboBox();
    cbMode->addItems({"Разовый запуск", "По таймеру"});
    connect(cbMode, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int idx){
        leTimerMs->setEnabled(idx == 1);
        if (idx == 0) m_timer->stop();
    });
    form->addRow("Режим:", cbMode);

    leTimerMs = new QLineEdit("5000");
    leTimerMs->setEnabled(false);
    form->addRow("Интервал (мс):", leTimerMs);

    mainLayout->addWidget(gb);

    QHBoxLayout *ctrlLayout = new QHBoxLayout();
    btnStart = new QPushButton("Старт");
    connect(btnStart, &QPushButton::clicked, this, &MainWindow::onStartClicked);

    btnPause = new QPushButton("Пауза");
    btnPause->setEnabled(false);
    connect(btnPause, &QPushButton::clicked, this, &MainWindow::onPauseClicked);

    ctrlLayout->addWidget(btnStart);
    ctrlLayout->addWidget(btnPause);
    mainLayout->addLayout(ctrlLayout);

    progressBar = new QProgressBar();
    mainLayout->addWidget(progressBar);

    lblStatus = new QLabel("Готов к работе");
    mainLayout->addWidget(lblStatus);
}

void MainWindow::startProcessing()
{
    // Проверка ключа
    if (leHexKey->text().length() != 16) {
        QMessageBox::warning(this, "Ошибка", "Ключ должен быть ровно 16 символов (8 байт)");
        return;
    }
    // Проверка существования папки с файлами
    QDir inputDir(leInDir -> text());
    if (!inputDir.exists()){
        QMessageBox::warning(this, "Ошибка","Входная папка не существует:\n" + leInDir->text() +"\n\nСоздайте папку или укажите правильный путь.");
        return;
    }

    m_worker->setSettings(
        leInDir->text(), leOutDir->text(), leMask->text(),
        cbDelete->isChecked(), cbConflict->currentIndex(),
        QByteArray::fromHex(leHexKey->text().toUtf8())
        );

    m_isWorking = true;
    m_isPaused = false;
    btnStart->setText("Стоп");
    btnPause->setEnabled(true);
    btnPause->setText("Пауза");
    progressBar->setValue(0);

    // Блокируем поля во время работы
    leInDir->setEnabled(false); leOutDir->setEnabled(false);

    // Подключаем кнопку "Стоп" к методу остановки
    connect(btnStart, &QPushButton::clicked, m_worker, &Worker::stopWork);

    if (!m_thread->isRunning()) m_thread->start();

    // Запускаем метод doWork() в потоке m_thread
    QMetaObject::invokeMethod(m_worker, "doWork", Qt::QueuedConnection);
}

void MainWindow::onStartClicked()
{
    if (!m_isWorking) {
        startProcessing();
    }
    // Если уже работает, кнопка сработает как "Стоп" благодаря connect выше
}

void MainWindow::onPauseClicked()
{
    if (!m_isWorking) return;
    if (m_isPaused) {
        m_worker->resumeWork();
        btnPause->setText("Пауза");
        m_isPaused = false;
    } else {
        m_worker->pauseWork();
        btnPause->setText("Продолжить");
        m_isPaused = true;
    }
}

void MainWindow::onWorkerFinished()
{
    m_isWorking = false;
    m_isPaused = false;
    btnStart->setText("Старт");
    btnPause->setEnabled(false);
    btnPause->setText("Пауза");
    leInDir->setEnabled(true); leOutDir->setEnabled(true);

    // Отключаем кнопку стоп
    disconnect(btnStart, &QPushButton::clicked, m_worker, &Worker::stopWork);

    if (cbMode->currentIndex() == 1) {
        m_timer->start(leTimerMs->text().toInt());
        lblStatus->setText("Ожидание таймера...");
    } else {
        lblStatus->setText("Готово");
    }
}

void MainWindow::onLog(const QString &msg) { lblStatus->setText(msg); }
void MainWindow::onProgress(int val) { progressBar->setValue(val); }

// Корректное закрытие программы
void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_isWorking) {
        lblStatus->setText("Завершение работы...");
        m_worker->stopWork(); // Даем команду остановиться

        // Ждем, пока поток реально завершится (максимум 3 секунды)
        if (m_thread->isRunning()) {
            m_thread->quit();
            m_thread->wait(3000);
        }
    }
    event->accept();
}