#pragma once

#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <memory>
#include <unordered_map>
#include <functional>

#include "MsgNode.h"

class CSession;

class LogicNode
{
	friend class LogicWorker;
public:
	LogicNode(std::shared_ptr<CSession> session, std::shared_ptr<RecvNode> recvnode)
		: _session(session), _recvnode(recvnode)
	{
	}

private:
	std::shared_ptr<CSession> _session;
	std::shared_ptr<RecvNode> _recvnode;
};

using FuncCallBack = std::function<void(std::shared_ptr<CSession> sess, const short& msg_id, const std::string& msg_data)>;


class LogicWorker
{
public:
	LogicWorker();
	~LogicWorker();
	void PostTask(std::shared_ptr<LogicNode> task);
	void RegisterCallBacks();

private:
	void task_callback(std::shared_ptr<LogicNode> task);

	std::thread _work_thread;
	std::queue <std::shared_ptr<LogicNode>> _task_que;
	std::atomic<bool> _b_stop;
	std::mutex _mtx;
	std::condition_variable _cv;
	std::unordered_map<short, FuncCallBack> _func_callbacks;
};
