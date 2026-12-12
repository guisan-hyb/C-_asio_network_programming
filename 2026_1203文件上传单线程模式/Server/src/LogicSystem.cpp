#include "LogicSystem.h"
#include "base64.h"
#include "ConfigMgr.h"
#include "UploadPath.h"

#include <fstream>
#include <iostream>
#include <filesystem>
#include <system_error>


LogicSystem::LogicSystem()
	: _b_stop(false)
{
	RegisterCallBack();
	_worker_thread = std::thread(&LogicSystem::DealMsg, this);
}

LogicSystem::~LogicSystem() {
	_b_stop = true;
	_cond.notify_all();
	_worker_thread.join();
}

void LogicSystem::PostMsgToQue(std::shared_ptr<LogicNode> msg) {
	std::unique_lock<std::mutex> ulk(_mtx);
	_msg_que.push(msg);
	if (_msg_que.size() == 1) {
		ulk.unlock();
		_cond.notify_one();
	}
}

void LogicSystem::DealMsg() {
	for (;;) {
		std::unique_lock<std::mutex> ulk(_mtx);
		_cond.wait(ulk, [this]() {
			return !_msg_que.empty() || _b_stop;
		});

		if (_b_stop) {
			while (!_msg_que.empty()) {
				auto& msg = _msg_que.front();
				std::cout << "recv msg id is: " << msg->_recvnode->GetMsgId() << std::endl;
				auto iter = _func_callbacks.find(msg->_recvnode->GetMsgId());
				if (iter == _func_callbacks.end()) {
					_msg_que.pop();
					continue;
				}

				try {
					iter->second(msg->_session, msg->_recvnode->GetMsgId(),
						std::string(msg->_recvnode->_data, msg->_recvnode->_total_len));
				}
				catch (const json::exception& e) { // 语法错误/类型错误
					std::cerr << "json exception in handler [" << msg->_recvnode->GetMsgId() << "]: "
						<< e.what() << std::endl;
				}
				catch (const std::exception& e) { // 兜底
					std::cerr << "json exception in handler [" << msg->_recvnode->GetMsgId() << "]: "
						<< e.what() << std::endl;
				}

				_msg_que.pop();
			}

			break;
		}

		auto& msg = _msg_que.front();
		std::cout << "recv_msg id is: " << msg->_recvnode->GetMsgId() << std::endl;
		auto iter = _func_callbacks.find(msg->_recvnode->GetMsgId());
		if (iter == _func_callbacks.end()) {
			std::cout << "msg id [" << msg->_recvnode->GetMsgId() << "] handler not found" << std::endl;
			_msg_que.pop();
			continue;
		}

		try {
			iter->second(msg->_session, msg->_recvnode->GetMsgId(),
				std::string(msg->_recvnode->_data, msg->_recvnode->_total_len));
		}
		catch (const json::exception& e) { 
			std::cerr << "json exception in handler [" << msg->_recvnode->GetMsgId() << "]: "
				<< e.what() << std::endl;
		}
		catch (const std::exception& e) { 
			std::cerr << "json exception in handler [" << msg->_recvnode->GetMsgId() << "]: "
				<< e.what() << std::endl;
		}

		_msg_que.pop();
	}
}

void LogicSystem::RegisterCallBack() {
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

		std::string data = src_root.at("data").get<std::string>();
		std::string decoded = base64_decode(data); // 解码

		auto md5 = src_root.at("md5").get<std::string>();
		auto seq = src_root.at("seq").get<int>();
		auto name = src_root.at("name").get<std::string>();
		auto total_size = src_root.at("total_size").get<int>();
		auto trans_size = src_root.at("trans_size").get<int>();
		
		auto upload_root = ConfigMgr::GetInst().GetUploadRoot(); // 从配置文件读取目录路径: <ft_server.exe 所在目录>/uploads
		std::error_code ec;
		std::filesystem::create_directories(upload_root, ec);
		if (ec) {
			std::cerr << "无法创建上传目录 " << upload_root << ": "
				<< ec.message() << std::endl;
			root["error"] = ErrorCodes::FileSaveFailed;
			send_reply(root);
			return;
		}

		auto final_path = upload_path::BuildFinalPath(upload_root, md5, name);// 最终文件路径
		auto part_path = upload_path::BuildPartPath(final_path); // 临时文件路径

		if (seq != 1) {
			auto iter = _map_md5_files.find(md5);
			if (iter == _map_md5_files.end()) {
				root["error"] = ErrorCodes::FileNotExists;
				send_reply(root);
				return;
			}
		}

		std::ofstream outfile;
		// 第一个包
		if (seq == 1) {
			if (trans_size != decoded.size()) {
				root["error"] = ErrorCodes::FileSaveFailed;
				send_reply(root);
				return;
			}

			// 打开文件, 如果存在则清空, 不存在则创建
			outfile.open(part_path, std::ios::binary | std::ios::trunc);

			// 构建数据存储
			auto file_info = std::make_shared<FileInfo>(
				seq,
				name,
				total_size,
				trans_size,
				final_path
			);

			std::lock_guard<std::mutex> lk(_file_mtx);
			_map_md5_files[md5] = file_info;
		}
		else {
			// 保存为文件
			outfile.open(part_path, std::ios::binary | std::ios::app);
			std::lock_guard<std::mutex> lk(_file_mtx);
			auto file_info = _map_md5_files[md5];

			if (seq != file_info->_seq + 1) {
				// 跳号 或 重复, 拒绝写入
				root["error"] = ErrorCodes::FileSaveFailed;
				send_reply(root);
				return;
			}

			const auto expected_trans_size = file_info->_trans_size + decoded.size();
			if (trans_size != expected_trans_size) {
				root["error"] = ErrorCodes::FileSaveFailed;
				send_reply(root);
				return;
			}

			file_info->_seq = seq;
			file_info->_trans_size = trans_size;
		}

		if (!outfile) {
			std::cerr << "无法打开文件进行写入" << std::endl;
			root["error"] = ErrorCodes::FileSaveFailed;
			send_reply(root);
			return;
		}

		outfile.write(decoded.data(), decoded.size());
		if (!outfile) {
			std::cerr << "写入文件失败" << std::endl;
			root["error"] = ErrorCodes::FileSaveFailed;
			send_reply(root);
			return;
		}

		outfile.close();
		if (!outfile) {
			std::cerr << "保存文件失败" << std::endl;
			root["error"] = ErrorCodes::FileSaveFailed;
			send_reply(root);
			return;
		}

		if (trans_size == total_size) {
			const auto actual_size = std::filesystem::file_size(part_path, ec);
			if (ec || actual_size != total_size) {
				std::cerr << "实际传输大小不等于约定大小" << std::endl;
				root["error"] = ErrorCodes::FileSaveFailed;
				send_reply(root);
				return;
			}

			std::filesystem::remove(final_path, ec);
			ec.clear();
			std::filesystem::rename(part_path, final_path, ec);
			if (ec) {
				std::cerr << "临时文件重命名失败: " << ec.message() << std::endl;
				root["error"] = ErrorCodes::FileSaveFailed;
				send_reply(root);
				return;
			}

			{
				std::lock_guard<std::mutex> lk(_file_mtx);
				_map_md5_files.erase(md5);
			}
		}

		std::cout << "文件已经成功保存: " << name << std::endl;

		root["error"] = ErrorCodes::Success;
		root["total_size"] = total_size;
		root["seq"] = seq;
		root["name"] = name;
		root["trans_size"] = trans_size;
		root["md5"] = md5;
		send_reply(root);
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
		
		auto iter = _map_md5_files.find(md5);
		if (iter == _map_md5_files.end()) {
			root["error"] = ErrorCodes::FileNotExists;
			send_reply(root);
			return;
		}

		root["error"] = ErrorCodes::Success;
		root["total_size"] = iter->second->_total_size;
		root["seq"] = iter->second->_seq;
		root["name"] = iter->second->_name;
		root["trans_size"] = iter->second->_trans_size;
		root["md5"] = md5;
		send_reply(root);
	};
}

