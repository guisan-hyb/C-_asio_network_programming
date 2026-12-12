#include "tcpclient.h"
#include <QMessageBox>
#include <QJsonObject>
#include <QJsonDocument>
#include "const.h"
#include <QFile>
#include <QCryptographicHash>


TcpClient::~TcpClient()
{

}

void TcpClient::connectToServer(const QString &host, quint16 port)
{
    _socket->connectToHost(host,port);
}

void TcpClient::disconnectFromServer()
{
    if(_socket->state() != QAbstractSocket::ConnectedState) return;

    _socket->disconnectFromHost();

    // 或者使用 socket->close(); 立即关闭连接
    if(_socket->waitForDisconnected(3000)){

    }else{
        emit sig_net_error(QString("关闭错误%1").arg(_socket->errorString()));
    }
}

void TcpClient::sendMsg(quint16 id, QByteArray data)
{
    //发送信号，统一交给槽函数处理，这么做的好处是多线程安全
    emit sig_send_msg(id,data);
}

bool TcpClient::isConnected()
{
    return _socket->state() == QAbstractSocket::ConnectedState;
}

TcpClient::TcpClient(QObject *parent)
    : QObject(parent), _socket(new QTcpSocket(this)), _bytes_sent(0), _pending(false)
{
    //连接 连接成功信号和槽函数
    connect(_socket, &QTcpSocket::connected, this, &TcpClient::slot_connected);
    //连接 读数据信号和槽函数
    connect(_socket, &QTcpSocket::readyRead, this, &TcpClient::slot_ready_read);
    //连接 断开连接信号和槽函数
    connect(_socket, &QTcpSocket::disconnected, this, &TcpClient::slot_disconnected);
    //连接 出错信号和槽函数
    connect(_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::errorOccurred),
                  this, &TcpClient::slot_error_occured);

    //连接 发送数据信号和槽函数
    connect(this, &TcpClient::sig_send_msg, this, &TcpClient::slot_send_msg); // 逻辑处理里面，用于提交发送请求

    // 连接信号
    connect(_socket, &QTcpSocket::bytesWritten, this, [this](qint64 bytes) {
        _bytes_sent += bytes;

        // 尚未全部从 QTcpSocket 写缓冲中写出去，继续等待下一次通知
        if (_bytes_sent < _current_block.size()) {
            return;
        }

        // 当前块已经完成
        _current_block.clear();
        _bytes_sent = 0;

        if (_send_queue.isEmpty()) {
            _pending = false;
            return;
        }

        // 取出下一条消息
        _current_block = _send_queue.dequeue();
        _pending = true;

        const qint64 accepted = _socket->write(_current_block);
        if (accepted < 0) {
            _pending = false;
            _current_block.clear();
            emit sig_net_error(_socket->errorString());
        }
    });// 异步推进发送进度
}

void TcpClient::processData()
{
    while(_buffer.size() >= TCP_HEAD_LEN){
        // 先取出6字节头部
        auto head_byte = _buffer.left(TCP_HEAD_LEN);
        QDataStream stream(head_byte);
        stream.setByteOrder(QDataStream::BigEndian); // 设置为大端模式

        // 读取ID
        quint16 msg_id;
        stream >> msg_id;

        // 读取长度
        quint32 body_len;
        stream >> body_len;

        if(_buffer.size() >= TCP_HEAD_LEN + body_len){
            // 完整的消息体已经接受
            QByteArray body = _buffer.mid(TCP_HEAD_LEN, body_len);
            // 更新buffer, 去掉完整的消息包
            _buffer = _buffer.mid(TCP_HEAD_LEN+body_len);

            // 解析服务器发过来的消息
            QJsonDocument jsonDoc = QJsonDocument::fromJson(body);
            if(jsonDoc.isNull()){
                qDebug()<<"Failed to create JSON doc";
                _socket->close();
                return;
            }

            if(!jsonDoc.isObject()){
                qDebug()<<"JSON is not an object";
                _socket->close();
                return;
            }

            QJsonObject jsonObject = jsonDoc.object();
            emit sig_logic_process(msg_id,jsonObject);
        }else{
            //消息未完全接受，所以中断
            break;
        }
    }
}

void TcpClient::slot_connected()
{
    // 重置按钮
    emit sig_connected(true);
}

void TcpClient::slot_ready_read()
{
    // 读取所有数据
    QByteArray data = _socket->readAll();
    // 将数据缓存起来
    _buffer.append(data);
    // 处理收到的数据
    processData();
}

void TcpClient::slot_disconnected()
{
    //连接断开,发送信号通知主界面弹窗
    emit sig_net_error(QString("连接断开"));
}

void TcpClient::slot_error_occured(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    // 产生错误，发送主界面弹窗
    emit sig_net_error(QString("网络错误: %1 !").arg(_socket->errorString()));
    // 出错则判断连接状态并重置
    if(_socket->state() != QAbstractSocket::ConnectedState){
        return;
    }

    // 出错则关闭链接
    _socket->close();
}

void TcpClient::slot_send_msg(quint16 id, QByteArray body)
{
    // 如果连接有异常则则直接返回
    if(_socket->state() != QAbstractSocket::ConnectedState){
        emit sig_net_error(QString("断开连接无法发送"));
        return;
    }

    // 获取body长度
    quint32 bodyLength = body.size();

    // 创建字节数组
    QByteArray data;
    // 绑定字节数组
    QDataStream stream(&data, QIODevice::WriteOnly);
    // 设置大端模式
    stream.setByteOrder(QDataStream::BigEndian);

    // 写入ID
    stream << id;
    // 写入长度
    stream << bodyLength;
    // 写入包体
    data.append(body);

    if(_pending){
        _send_queue.enqueue(data);
        return;
    }

    // 没有正在发送，把这包设为“当前块”，重置计数，并写出去
    _current_block = data; // ← 保存当前正在发送的 block
    _bytes_sent = 0; // ← 归零
    _pending = true; // ← 标记正在发送
    // 发送消息
    _socket->write(data);
}

