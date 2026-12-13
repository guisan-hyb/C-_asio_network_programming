#include "LogicSystem.h"
#include "LogicWorker.h"

#include <fstream>
#include <iostream>
#include <filesystem>
#include <system_error>


LogicSystem::LogicSystem() {
	for (int i = 0; i < LOGIC_WORKER_COUNT; i++) {
		_workers.push_back(std::make_shared<LogicWorker>());
	}
}

LogicSystem::~LogicSystem() {

}

void LogicSystem::PostMsgToQue(std::shared_ptr<LogicNode> msg, int index) {
	_workers[index]->PostTask(msg);
}

void LogicSystem::AddMD5File(const std::string& md5, std::shared_ptr<FileInfo> file_info) {
	std::lock_guard<std::mutex> lk(_file_mtx);
	_map_md5_files[md5] = file_info;
}

std::shared_ptr<FileInfo> LogicSystem::GetFileInfo(const std::string& md5) {
	std::lock_guard<std::mutex> lk(_file_mtx);
	auto iter = _map_md5_files.find(md5);
	if (iter == _map_md5_files.end()) {
		return nullptr;
	}

	return iter->second;
}

void LogicSystem::RemoveFileInfo(const std::string& md5) {
	std::lock_guard<std::mutex> lk(_file_mtx);
	_map_md5_files.erase(md5);
}
