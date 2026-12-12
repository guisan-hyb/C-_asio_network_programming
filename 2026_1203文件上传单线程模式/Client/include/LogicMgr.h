#ifndef LOGICMGR_H
#define LOGICMGR_H

#include "singleton.h"
#include <functional>
#include <QMap>
#include <QJsonObject>
#include <QObject>
#include <QThread>

class LogicWorker : public QObject
{
    Q_OBJECT
public:
    LogicWorker(QObject* parent = nullptr);
    void InitHandlers();

private:
    QMap<quint32, std::function<void(QJsonObject obj)>> _handlers;

signals:
    void sig_trans_size(int trans_size);
    void sig_upload_finished(bool success, const QString& message);
    void sig_test_finished(bool success, const QString& message);

public slots:
    void slot_logic_process(quint16 msgid, QJsonObject obj);
};


// QObject 放在前面
class LogicMgr : public QObject, public Singleton<LogicMgr>
{
    Q_OBJECT
    friend class Singleton<LogicMgr>;
public:
    ~LogicMgr();

private:
    LogicMgr();
    LogicWorker* _worker;
    QThread* _work_thread;

signals:
    void sig_logic_process(quint16 msgid, QJsonObject obj);
    void sig_trans_size(int trans_size);
    void sig_upload_finished(bool success, const QString& message);
    void sig_test_finished(bool success, const QString& message);
};

#endif // LOGICMGR_H
