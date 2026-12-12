#pragma once

#include <QMainWindow>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

public slots:
    void setConnected(bool connected);
    void setUploading(bool uploading);
    void setTransferProgress(qint64 completed, qint64 total);
    void setStatusText(const QString& text);
    void showNetworkError(const QString& message);

signals:
    void connectRequested(const QString& host, quint16 port);
    void uploadRequested(const QString& filePath);
    void echoRequested();

private slots:
    void chooseFile();
    void connectToServer();
    void uploadFile();
    void sendEcho();

private:
    void updateControls();
    void setSelectedFile(const QString& filePath);

    Ui::MainWindow* ui_;
    QString selectedFilePath_;
    bool connected_ = false;
    bool uploading_ = false;
};
