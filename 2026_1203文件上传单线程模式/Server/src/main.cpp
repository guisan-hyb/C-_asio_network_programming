#include <csignal>
#include <thread>
#include <mutex>
#include <iostream>

#include "AsioIOServicePool.h"
#include "CServer.h"
#include "ConfigMgr.h"

bool b_stop = false;
std::condition_variable cond_quit;
std::mutex mtx_quit;

int main() {
	auto server_port = ConfigMgr::GetInst()["Server"]["Port"];

	std::shared_ptr<AsioIOServicePool> pool = nullptr;
	try {
		pool = AsioIOServicePool::GetInst();

		net::io_context ioc;
		net::signal_set signals(ioc, SIGINT, SIGTERM);
		
		signals.async_wait([&ioc, pool](auto, auto) {
			ioc.stop();
			pool->Stop();
		});

		CServer s(ioc, std::stoi(server_port));
		ioc.run();
	}
	catch (std::exception& e) {
		if (pool) {
			pool->Stop();
		}

		std::cerr << "Exception: " << e.what() << std::endl;
	}

	return 0;
}