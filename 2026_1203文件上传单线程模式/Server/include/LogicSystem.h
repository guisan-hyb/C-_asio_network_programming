#pragma once

#include "Singleton.h"
#include "CSession.h"
#include "const.h"

#include <filesystem>
#include <functional>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include <mutex>
#include <condition_variable>
#include <utility>

using json = nlohmann::json;


// 不是文件内容容器, 是 一次文件上传的持续状态
class FileInfo {
public:
	FileInfo(int seq = 0, const std::string& name = "", int total_size = 0,
		int trans_size = 0, std::filesystem::path file_path = {})
		: _seq(seq), _name(name), _total_size(total_size),
		_trans_size(trans_size), _file_path(std::move(file_path))
	{ }

	int _seq; // 块序号
	std::string _name; // 文件名
	int _total_size; // 文件总大小
	int _trans_size; // 累计已传字节数
	std::filesystem::path _file_path; // 服务端保存路径 -> 应当保存最终路径，而不是临时路径
};


using FuncCallBack = std::function<void(std::shared_ptr<CSession> sess, const short& msg_id, const std::string& msg_data)>;

class LogicSystem : public Singleton<LogicSystem>
{
	friend class Singleton<LogicSystem>;
public:
	~LogicSystem();
	void PostMsgToQue(std::shared_ptr<LogicNode> msg);

private:
	LogicSystem();
	void DealMsg();
	void RegisterCallBack();

	std::thread _worker_thread;
	std::queue<std::shared_ptr<LogicNode>> _msg_que;
	std::mutex _mtx;
	std::condition_variable _cond;
	std::atomic<bool> _b_stop;

	std::unordered_map<short, FuncCallBack> _func_callbacks;
	std::unordered_map<std::string, std::shared_ptr<FileInfo>> _map_md5_files; // 同一个文件的多个分块可以找回同一份上传状态，不同文件也可以并行上传
	std::mutex _file_mtx;
};
