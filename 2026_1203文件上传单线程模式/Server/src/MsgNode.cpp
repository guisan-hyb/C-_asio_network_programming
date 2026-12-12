#include <boost/asio.hpp>
#include "MsgNode.h"
#include "const.h"

namespace net = boost::asio;

RecvNode::RecvNode(int max_len, short msg_id)
	: MsgNode(max_len) , _msg_id(msg_id)
{

}

short RecvNode::GetMsgId() {
	return _msg_id;
}

SendNode::SendNode(const char* msg, int max_len, short msg_id)
	: MsgNode(max_len + HEAD_TOTAL_LEN), _msg_id(msg_id)
{
	short msg_id_to_net = net::detail::socket_ops::host_to_network_short(_msg_id);
	memcpy(_data, &msg_id_to_net, HEAD_ID_LEN);

	int max_len_to_net = net::detail::socket_ops::host_to_network_long(max_len);
	memcpy(_data + HEAD_ID_LEN, &max_len_to_net, HEAD_DATA_LEN);

	memcpy(_data + HEAD_TOTAL_LEN, msg, max_len);
}

short SendNode::GetMsgId() {
	return _msg_id;
}

