#include "CServer.h"
#include "CSession.h"
#include "AsioIOServicePool.h"
#include "UserMgr.h"

#include <iostream>


CServer::CServer(net::io_context& ioc, short port_num)
	: _acceptor(ioc, { net::ip::tcp::v4(), static_cast<net::ip::port_type>(port_num)})
{
	StartAccept();
}

CServer::~CServer() {

}

void CServer::ClearSession(const std::string& session_id) {
	std::lock_guard<std::mutex> lk(_mtx);

	auto it = _sessions.find(session_id);
	if (it == _sessions.end()) return;

	int uid = it->second->GetUserId();

	UserMgr::GetInst()->RmvUserSession(uid);
	_sessions.erase(it);
}

void CServer::StartAccept() {
	auto& io_service = AsioIOServicePool::GetInst()->GetIOService();
	auto new_session = std::make_shared<CSession>(io_service, this);
	_acceptor.async_accept(new_session->GetSocket(), [this, new_session](boost::system::error_code ec) {
		if (!ec) {
			new_session->Start();
			std::lock_guard<std::mutex> lk(_mtx);
			_sessions[new_session->GetSessionId()] = new_session;
		}
		else {
			std::cerr << "session accept failed, error is " << ec.what() << std::endl;
		}

		StartAccept();
	});
}
