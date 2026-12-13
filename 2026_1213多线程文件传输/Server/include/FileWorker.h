#pragma once

#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <filesystem>

class CSession;

class FileTask {
public:
	FileTask(std::shared_ptr<CSession> session, const std::string& md5, int seq, std::string name,
		int total_size, int trans_size, int last, std::string file_data)
		: _session(session), _md5(md5), _seq(seq), _name(name), _total_size(total_size),
		_trans_size(trans_size), _last(last), _file_data(file_data)
	{ }

	~FileTask() {

	}

	std::shared_ptr<CSession> _session;
	std::string _md5;
	int _seq;
	std::string _name;
	int _total_size;
	int _trans_size;
	int _last;
	std::string _file_data;
};



class FileWorker
{
public:
	FileWorker();
	~FileWorker();
	void PostTask(std::shared_ptr<FileTask> task);

private:
	void task_callback(std::shared_ptr<FileTask> file_task);

	std::thread _file_work_thread;
	std::queue<std::shared_ptr<FileTask>> _file_task_que;
	std::atomic<bool> _b_stop;
	std::mutex _mtx;
	std::condition_variable _cv;
};
