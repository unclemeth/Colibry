#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QThread>
#include <QTimer>

class QLineEdit;
class QCheckBox;
class QComboBox;
class QPushButton;
class QProgressBar;
class QLabel;
class Worker;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event) override; // Для корректного закрытия

private slots:
    void onStartClicked();
    void onPauseClicked();
    void onWorkerFinished();
    void onLog(const QString &msg);
    void onProgress(int val);

private:
    void setupUI();
    void startProcessing();

    // Элементы интерфейса
    QLineEdit *leInDir, *leOutDir, *leMask, *leHexKey, *leTimerMs;
    QCheckBox *cbDelete;
    QComboBox *cbConflict, *cbMode;
    QPushButton *btnStart, *btnPause;
    QProgressBar *progressBar;
    QLabel *lblStatus;

    // Логика
    QThread *m_thread;
    Worker *m_worker;
    QTimer *m_timer;
    bool m_isWorking;
    bool m_isPaused;
};
#endif // MAINWINDOW_H