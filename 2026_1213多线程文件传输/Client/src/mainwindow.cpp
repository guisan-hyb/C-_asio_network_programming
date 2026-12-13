#include "mainwindow.h"

#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QIntValidator>
#include <QMessageBox>
#include <algorithm>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui_(new Ui::MainWindow)
{
    ui_->setupUi(this);

    ui_->ipEd->setText(QStringLiteral("127.0.0.1"));
    ui_->portEd->setText(QStringLiteral("8080"));
    ui_->portEd->setValidator(new QIntValidator(1, 65535, ui_->portEd));
    ui_->fileLb->setText(QStringLiteral("尚未选择文件"));
    ui_->progressLb->setText(QStringLiteral("上传进度：0 字节"));
    ui_->progressBar->setRange(0, 100);
    ui_->progressBar->setValue(0);

    connect(ui_->fileBtn, &QPushButton::clicked,
            this, &MainWindow::chooseFile);
    connect(ui_->conBtn, &QPushButton::clicked,
            this, &MainWindow::connectToServer);
    connect(ui_->uploadBtn, &QPushButton::clicked,
            this, &MainWindow::uploadFile);
    connect(ui_->testBtn, &QPushButton::clicked,
            this, &MainWindow::sendEcho);

    updateControls();
    setStatusText(QStringLiteral("请先连接服务器"));
}

MainWindow::~MainWindow()
{
    delete ui_;
}

void MainWindow::setConnected(bool connected)
{
    connected_ = connected;

    if (!connected_) {
        uploading_ = false;
        setStatusText(QStringLiteral("未连接"));
    } else {
        setStatusText(QStringLiteral("已连接"));
    }

    updateControls();
}

void MainWindow::setUploading(bool uploading)
{
    uploading_ = uploading;
    updateControls();
}

void MainWindow::setTransferProgress(qint64 completed, qint64 total)
{
    if (total <= 0) {
        ui_->progressBar->setRange(0, 100);
        ui_->progressBar->setValue(0);
        return;
    }

    const int range = static_cast<int>(std::min<qint64>(total, 1000000));
    const int value = static_cast<int>(
        std::clamp<qint64>(completed, 0, total) * range / total);

    ui_->progressBar->setRange(0, range);
    ui_->progressBar->setValue(value);
    ui_->progressLb->setText(
        QStringLiteral("上传进度：%1 / %2 字节").arg(completed).arg(total));
}

void MainWindow::setStatusText(const QString& text)
{
    statusBar()->showMessage(text);
}

void MainWindow::showNetworkError(const QString& message)
{
    setConnected(false);
    setStatusText(QStringLiteral("网络错误"));
    QMessageBox::warning(this, QStringLiteral("网络错误"), message);
}

void MainWindow::chooseFile()
{
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择要上传的文件"),
        QString(),
        QStringLiteral("所有文件 (*.*)"));

    if (!filePath.isEmpty()) {
        setSelectedFile(filePath);
    }
}

void MainWindow::connectToServer()
{
    const QString host = ui_->ipEd->text().trimmed();
    bool portOk = false;
    const quint16 port = ui_->portEd->text().toUShort(&portOk);

    if (host.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("参数错误"),
                             QStringLiteral("服务器地址不能为空。"));
        return;
    }

    if (!portOk || port == 0) {
        QMessageBox::warning(this, QStringLiteral("参数错误"),
                             QStringLiteral("端口必须是 1 到 65535。"));
        return;
    }

    ui_->conBtn->setEnabled(false);
    setStatusText(QStringLiteral("正在连接 %1:%2 ...").arg(host).arg(port));
    emit connectRequested(host, port);
}

void MainWindow::uploadFile()
{
    if (selectedFilePath_.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选择文件"),
                                 QStringLiteral("请先选择要上传的文件。"));
        return;
    }

    setUploading(true);
    setStatusText(QStringLiteral("正在上传：%1")
                      .arg(QFileInfo(selectedFilePath_).fileName()));
    emit uploadRequested(selectedFilePath_);
}

void MainWindow::sendEcho()
{
    setStatusText(QStringLiteral("已发送测试通信请求"));
    emit echoRequested();
}

void MainWindow::updateControls()
{
    const bool hasFile = !selectedFilePath_.isEmpty();

    ui_->conBtn->setEnabled(!connected_ && !uploading_);
    ui_->fileBtn->setEnabled(!uploading_);
    ui_->uploadBtn->setEnabled(connected_ && hasFile && !uploading_);
    ui_->testBtn->setEnabled(connected_ && !uploading_);
    ui_->ipEd->setEnabled(!connected_ && !uploading_);
    ui_->portEd->setEnabled(!connected_ && !uploading_);
}

void MainWindow::setSelectedFile(const QString& filePath)
{
    const QFileInfo fileInfo(filePath);
    selectedFilePath_ = fileInfo.absoluteFilePath();

    ui_->fileLb->setText(QStringLiteral("%1  (%2 字节)")
                             .arg(fileInfo.fileName())
                             .arg(fileInfo.size()));
    ui_->fileLb->setToolTip(selectedFilePath_);
    ui_->progressLb->setText(QStringLiteral("上传进度：0 / %1 字节")
                                 .arg(fileInfo.size()));
    ui_->progressBar->setRange(0, 100);
    ui_->progressBar->setValue(0);

    updateControls();
}
