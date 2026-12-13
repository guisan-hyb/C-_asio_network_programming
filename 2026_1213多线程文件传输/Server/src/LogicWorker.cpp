#include "LogicWorker.h"
#include "FileSystem.h"
#include "CSession.h"
#include "LogicSystem.h"
#include "ConfigMgr.h"
#include "base64.h"
#include "UploadPath.h"

#include <iostream>
#include <fstream>

LogicWorker::LogicWorker()
	: _b_stop(false)
{
	RegisterCallBacks();

	_work_thread = std::thread([this]() {
		while (!_b_stop) {
			std::unique_lock<std::mutex> ulk(_mtx);
			_cv.wait(ulk, [this]() {
				return _b_stop || !_task_que.empty();
			});

			if (_b_stop) break;

			auto task = _task_que.front();
			_task_que.pop();
			ulk.unlock();
			task_callback(task);
		}
	});
}

LogicWorker::~LogicWorker() {
	_b_stop = true;
	_cv.notify_one();
	_work_thread.join();
}

void LogicWorker::PostTask(std::shared_ptr<LogicNode> task) {
	std::lock_guard<std::mutex> lk(_mtx);
	_task_que.push(task);
	_cv.notify_one();
}

void LogicWorker::RegisterCallBacks() {
	_func_callbacks[ID_TEST_MSG_REQ] = [this](std::shared_ptr<CSession> sess, const short& msg_id, const std::string& msg_data) {
		json root;
		auto send_reply = [sess](json& response) {
			std::string json_str = response.dump();
			sess->Send(json_str, ID_TEST_MSG_RSP);
			};

		json src_root;
		try {
			src_root = json::parse(msg_data);
		}
		catch (const json::exception& e) {
			std::cerr << "LoginHandler parse json error: " << e.what() << std::endl;
			root["error"] = ErrorCodes::Error_Json;
			send_reply(root);
			return;
		}

		if (!src_root.is_object() ||
			!src_root.contains("data") || !src_root["data"].is_string()) {
			root["error"] = ErrorCodes::Error_Json;
			send_reply(root);
			return;
		}

		std::string data = src_root.at("data").get<std::string>();
		std::cout << "recv test data is: " << data << std::endl;

		root["error"] = ErrorCodes::Success;
		root["data"] = data;
		send_reply(root);
		};

	_func_callbacks[ID_UPLOAD_FILE_REQ] = [this](std::shared_ptr<CSession> sess, const short& msg_id, const std::string& msg_data) {
		json root;
		auto send_reply = [sess](json& response) {
			std::string json_str = response.dump();
			sess->Send(json_str, ID_UPLOAD_FILE_RSP);
			};

		json src_root;
		try {
			src_root = json::parse(msg_data);
		}
		catch (const json::exception& e) {
			std::cerr << "LoginHandler parse json error: " << e.what() << std::endl;
			root["error"] = ErrorCodes::Error_Json;
			send_reply(root);
			return;
		}

		if (!src_root.is_object() ||
			!src_root.contains("data") || !src_root["data"].is_string()) {
			root["error"] = ErrorCodes::Error_Json;
			send_reply(root);
			return;
		}

		auto md5 = src_root.at("md5").get<std::string>();
		auto seq = src_root.at("seq").get<int>();
		auto name = src_root.at("name").get<std::string>();
		auto total_size = src_root.at("total_size").get<int>();
		auto trans_size = src_root.at("trans_size").get<int>();
		auto last = src_root.at("last").get<int>();
		auto file_data = src_root.at("data").get<std::string>();

		if (seq != 1) {
			auto file_info = LogicSystem::GetInst()->GetFileInfo(md5);
			if (file_info == nullptr) {
				root["error"] = ErrorCodes::FileNotExists;
				send_reply(root);
				return;
			}
		}

		std::hash<std::string> hash_fn;
		std::size_t hash_value = hash_fn(name); // 一个文件对应一个哈希值，根据该哈希值投放到某个处理文件的线程当中
		int index = hash_value % FILE_WORKER_COUNT;

		// 第一个包
		if (seq == 1) {
			auto file_info = std::make_shared<FileInfo>(
				seq,
				name,
				total_size,
				trans_size
			);

			LogicSystem::GetInst()->AddMD5File(md5, file_info);
		}
		else {
			auto file_info = LogicSystem::GetInst()->GetFileInfo(md5);
			if (file_info == nullptr) {
				root["error"] = ErrorCodes::FileNotExists;
				send_reply(root);
				return;
			}

			std::lock_guard<std::mutex> lk(file_info->_mtx);
			if (seq != file_info->_seq + 1) {
				root["error"] = ErrorCodes::FileSaveFailed;
				send_reply(root);
				return;
			}

			file_info->_seq = seq;
			file_info->_trans_size = trans_size;
		}

		FileSystem::GetInst()->PostMsgToQue(
			std::make_shared<FileTask>(sess, md5, seq, name, total_size, trans_size, last, file_data),
			index
		);
	};

	_func_callbacks[ID_SYNC_FILE_REQ] = [this](std::shared_ptr<CSession> sess, const short& msg_id, const std::string& msg_data) {
		json root;
		auto send_reply = [sess](json& response) {
			std::string json_str = response.dump();
			sess->Send(json_str, ID_SYNC_FILE_RSP);
			};

		json src_root;
		try {
			src_root = json::parse(msg_data);
		}
		catch (const json::exception& e) {
			std::cerr << "LoginHandler parse json error: " << e.what() << std::endl;
			root["error"] = ErrorCodes::Error_Json;
			send_reply(root);
			return;
		}

		if (!src_root.is_object() ||
			!src_root.contains("md5") || !src_root["md5"].is_string()) {
			root["error"] = ErrorCodes::Error_Json;
			send_reply(root);
			return;
		}

		auto md5 = src_root.at("md5").get<std::string>();

		auto file = LogicSystem::GetInst()->GetFileInfo(md5);
		if (file == nullptr) {
			root["error"] = ErrorCodes::FileNotExists;
			send_reply(root);
			return;
		}

		std::lock_guard<std::mutex> lk(file->_mtx);
		root["error"] = ErrorCodes::Success;
		root["total_size"] = file->_total_size;
		root["seq"] = file->_seq;
		root["name"] = file->_name;
		root["trans_size"] = file->_trans_size;
		root["md5"] = md5;
		send_reply(root);
		};
}


void LogicWorker::task_callback(std::shared_ptr<LogicNode> task) {
	std::cout << "recv msg id is: " << task->_recvnode->GetMsgId() << std::endl;
	auto call_back_iter = _func_callbacks.find(task->_recvnode->GetMsgId());

	if (call_back_iter == _func_callbacks.end()) return;

	try {
		call_back_iter->second(task->_session, task->_recvnode->GetMsgId(),
			std::string(task->_recvnode->_data, task->_recvnode->_total_len));
	}
	catch (const std::exception& e) {
		std::cerr << "logic task exception: " << e.what() << std::endl;
		if (task->_recvnode->GetMsgId() == ID_UPLOAD_FILE_REQ) {
			json root;
			root["error"] = ErrorCodes::FileSaveFailed;
			std::string json_str = root.dump();
			task->_session->Send(json_str, ID_UPLOAD_FILE_RSP);
		}
	}
}
