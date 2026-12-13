#include "FileWorker.h"
#include "CSession.h"
#include "LogicSystem.h"
#include "base64.h"
#include "ConfigMgr.h"
#include "UploadPath.h"

#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>

namespace {

void SendUploadResult(const std::shared_ptr<FileTask>& task, int error,
	const std::string& message = {})
{
	json root;
	root["error"] = error;
	root["total_size"] = task->_total_size;
	root["seq"] = task->_seq;
	root["name"] = task->_name;
	root["trans_size"] = task->_trans_size;
	root["md5"] = task->_md5;
	root["last"] = task->_last;
	if (!message.empty()) {
		root["message"] = message;
	}

	std::string json_str = root.dump();
	task->_session->Send(json_str, ID_UPLOAD_FILE_RSP);
}

void FailUpload(const std::shared_ptr<FileTask>& task,
	const std::filesystem::path& part_path, const std::string& message)
{
	std::error_code ec;
	if (!part_path.empty()) {
		std::filesystem::remove(part_path, ec);
	}
	LogicSystem::GetInst()->RemoveFileInfo(task->_md5);
	SendUploadResult(task, ErrorCodes::FileSaveFailed, message);
}

} // namespace

FileWorker::FileWorker()
	: _b_stop(false)
{
	_file_work_thread = std::thread([this]() {
		while (!_b_stop) {
			std::shared_ptr<FileTask> task;
			{
				std::unique_lock<std::mutex> ulk(_mtx);
				_cv.wait(ulk, [this]() {
					return _b_stop || !_file_task_que.empty();
				});

				if (_b_stop) break;

				task = _file_task_que.front();
				_file_task_que.pop();
			}

			try {
				task_callback(task);
			}
			catch (const std::exception& e) {
				std::cerr << "file task exception: " << e.what() << std::endl;
				try {
					auto upload_root = ConfigMgr::GetInst().GetUploadRoot();
					auto final_path = upload_path::BuildFinalPath(
						upload_root, task->_md5, task->_name);
					FailUpload(task, upload_path::BuildPartPath(final_path),
						"文件任务异常");
				}
				catch (...) {
					LogicSystem::GetInst()->RemoveFileInfo(task->_md5);
					SendUploadResult(task, ErrorCodes::FileSaveFailed,
						"文件任务异常");
				}
			}
		}
	});
}

FileWorker::~FileWorker() {
	_b_stop = true;
	_cv.notify_one();
	_file_work_thread.join();
}

void FileWorker::PostTask(std::shared_ptr<FileTask> task) {
	{
		std::lock_guard<std::mutex> lk(_mtx);
		_file_task_que.push(task);
	}

	_cv.notify_one();
}

void FileWorker::task_callback(std::shared_ptr<FileTask> task) {
	if (LogicSystem::GetInst()->GetFileInfo(task->_md5) == nullptr) {
		return;
	}

	auto upload_root = ConfigMgr::GetInst().GetUploadRoot();
	std::error_code ec;
	std::filesystem::create_directories(upload_root, ec);
	if (ec) {
		FailUpload(task, {}, "无法创建上传目录");
		return;
	}

	auto final_path = upload_path::BuildFinalPath(
		upload_root, task->_md5, task->_name);
	auto part_path = upload_path::BuildPartPath(final_path);

	std::string decoded = base64_decode(task->_file_data);
	if (task->_seq == 1 && task->_trans_size != decoded.size()) {
		FailUpload(task, part_path, "首块累计大小不正确");
		return;
	}

	const bool should_finish = task->_trans_size == task->_total_size;
	if ((task->_last != 0) != should_finish) {
		FailUpload(task, part_path, "last 标志与累计大小不一致");
		return;
	}

	std::ofstream outfile;
	if (task->_seq == 1) {
		outfile.open(part_path, std::ios::binary | std::ios::trunc);
	}
	else {
		outfile.open(part_path, std::ios::binary | std::ios::app);
	}

	if (!outfile) {
		FailUpload(task, part_path, "无法打开文件进行写入");
		return;
	}

	outfile.write(decoded.data(), decoded.size());
	if (!outfile) {
		FailUpload(task, part_path, "写入文件失败");
		return;
	}

	outfile.close();
	if (!outfile) {
		FailUpload(task, part_path, "保存文件失败");
		return;
	}

	if (should_finish) {
		const auto actual_size = std::filesystem::file_size(part_path, ec);
		if (ec || actual_size != task->_total_size) {
			FailUpload(task, part_path, "实际传输大小不等于约定大小");
			return;
		}

		std::filesystem::remove(final_path, ec);
		ec.clear();
		std::filesystem::rename(part_path, final_path, ec);
		if (ec) {
			FailUpload(task, part_path, "临时文件重命名失败");
			return;
		}

		LogicSystem::GetInst()->RemoveFileInfo(task->_md5);
		std::cout << "文件已经成功保存: " << task->_name << std::endl;
	}

	SendUploadResult(task, ErrorCodes::Success);
}
