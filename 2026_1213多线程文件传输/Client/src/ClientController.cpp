#include "ClientController.h"

#include "LogicMgr.h"
#include "TcpClient.h"
#include "const.h"
#include "mainwindow.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

ClientController::ClientController(MainWindow* window, QObject* parent)
    : QObject(parent)
    , window_(window)
{
    setupConnections();
}

void ClientController::setupConnections()
{
    connect(window_, &MainWindow::connectRequested,
            this, &ClientController::connectToServer);
    connect(window_, &MainWindow::uploadRequested,
            this, &ClientController::uploadFile);
    connect(window_, &MainWindow::echoRequested,
            this, &ClientController::sendEcho);

    connect(&TcpClient::Inst(), &TcpClient::sig_connected,
            window_, &MainWindow::setConnected);
    connect(&TcpClient::Inst(), &TcpClient::sig_net_error,
            window_, &MainWindow::showNetworkError);

    auto logicMgr = LogicMgr::Inst();
    connect(&TcpClient::Inst(), &TcpClient::sig_logic_process,
            logicMgr.get(), &LogicMgr::sig_logic_process);
    connect(logicMgr.get(), &LogicMgr::sig_trans_size,
            this, &ClientController::handleUploadProgress);
    connect(logicMgr.get(), &LogicMgr::sig_upload_finished,
            this, &ClientController::handleUploadFinished);
    connect(logicMgr.get(), &LogicMgr::sig_test_finished,
            this, &ClientController::handleTestFinished);
}

void ClientController::connectToServer(const QString& host, quint16 port)
{
    TcpClient::Inst().connectToServer(host, port);
}

void ClientController::uploadFile(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        failUpload(QStringLiteral("无法打开文件：%1").arg(file.errorString()));
        return;
    }

    const QFileInfo fileInfo(filePath);
    uploadTotalSize_ = static_cast<int>(fileInfo.size());

    QCryptographicHash hash(QCryptographicHash::Md5);
    if (!hash.addData(&file)) {
        failUpload(QStringLiteral("计算文件 MD5 失败"));
        return;
    }

    const QString md5 = QString::fromLatin1(hash.result().toHex());
    if (!file.seek(0)) {
        failUpload(QStringLiteral("无法重置文件读取位置"));
        return;
    }

    const int lastSeq = uploadTotalSize_ == 0
        ? 0
        : (uploadTotalSize_ + MAX_FILE_LEN - 1) / MAX_FILE_LEN;

    int seq = 0;
    int transferred = 0;
    while (!file.atEnd()) {
        const QByteArray block = file.read(MAX_FILE_LEN);
        if (block.isEmpty()) {
            break;
        }

        ++seq;
        transferred += block.size();

        QJsonObject request;
        request[QStringLiteral("md5")] = md5;
        request[QStringLiteral("name")] = fileInfo.fileName();
        request[QStringLiteral("seq")] = seq;
        request[QStringLiteral("trans_size")] = transferred;
        request[QStringLiteral("total_size")] = uploadTotalSize_;
        request[QStringLiteral("last")] = (transferred == uploadTotalSize_) ? 1 : 0;
        request[QStringLiteral("last_seq")] = lastSeq;
        request[QStringLiteral("data")] = QString::fromLatin1(block.toBase64());

        TcpClient::Inst().sendMsg(
            ID_UPLOAD_FILE_REQ,
            QJsonDocument(request).toJson(QJsonDocument::Compact));
    }

    window_->setStatusText(
        QStringLiteral("正在上传：%1").arg(fileInfo.fileName()));
}

void ClientController::sendEcho()
{
    QJsonObject request;
    request[QStringLiteral("data")] = QStringLiteral("hello world!");

    TcpClient::Inst().sendMsg(
        ID_TEST_MSG_REQ,
        QJsonDocument(request).toJson(QJsonDocument::Compact));
}

void ClientController::handleUploadProgress(int transSize)
{
    if (uploadTotalSize_ <= 0) {
        return;
    }

    window_->setTransferProgress(transSize, uploadTotalSize_);
}

void ClientController::handleUploadFinished(bool success, const QString& message)
{
    window_->setUploading(false);

    if (success) {
        window_->setTransferProgress(uploadTotalSize_, uploadTotalSize_);
        window_->setStatusText(QStringLiteral("上传完成"));
    } else {
        window_->setStatusText(message);
    }
}

void ClientController::handleTestFinished(bool success, const QString& message)
{
    if (success) {
        window_->setStatusText(QStringLiteral("测试通信成功：%1").arg(message));
    } else {
        window_->setStatusText(QStringLiteral("测试通信失败：%1").arg(message));
    }
}

void ClientController::failUpload(const QString& message)
{
    window_->setUploading(false);
    window_->setStatusText(QStringLiteral("上传失败：%1").arg(message));
}
