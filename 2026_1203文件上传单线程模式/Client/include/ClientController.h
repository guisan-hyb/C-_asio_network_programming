#pragma once

#include <QObject>
#include <QString>

class MainWindow;

class ClientController final : public QObject
{
    Q_OBJECT

public:
    explicit ClientController(MainWindow* window, QObject* parent = nullptr);

private slots:
    void connectToServer(const QString& host, quint16 port);
    void uploadFile(const QString& filePath);
    void sendEcho();

    void handleUploadProgress(int transSize);
    void handleUploadFinished(bool success, const QString& message);
    void handleTestFinished(bool success, const QString& message);

private:
    void setupConnections();
    void failUpload(const QString& message);

    MainWindow* window_;
    int uploadTotalSize_ = 0;
};
