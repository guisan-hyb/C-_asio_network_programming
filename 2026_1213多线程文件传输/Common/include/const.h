#ifndef CONST_H
#define CONST_H

#include <functional>

//TCP包头长度
#define TCP_HEAD_LEN 6
//TCP ID长度
#define TCP_ID_LEN 2
//TCP 长度字段的长度
#define TCP_LEN_LEN 4
//最大文件长度
#define MAX_FILE_LEN 2048



#define MAX_LENGTH  1024*4
//头部总长度
#define HEAD_TOTAL_LEN 6
//头部id长度
#define HEAD_ID_LEN 2
//头部数据长度
#define HEAD_DATA_LEN 4
// 接受队列最大个数
#define MAX_RECVQUE  2000000
// 发送队列最大个数
#define MAX_SENDQUE 2000000

//4个逻辑工作者
#define LOGIC_WORKER_COUNT 4
//4个文件工作者
#define FILE_WORKER_COUNT 4

enum MsgId {
    ID_TEST_MSG_REQ = 1001,       //测试消息
    ID_TEST_MSG_RSP = 1002,       //测试消息回包
    ID_UPLOAD_FILE_REQ = 1003,    //发送文件请求
    ID_UPLOAD_FILE_RSP = 1004,    //发送文件回复
    ID_SYNC_FILE_REQ = 1005,      //同步文件信息请求
    ID_SYNC_FILE_RSP = 1006,      //同步文件回复回复
};

enum RspErr{
    RSP_SUCCESS = 0,          //正常回包
    RSP_INVALID_ID = 1,       //消息id不正确
};

enum ErrorCodes {
    Success = 0,
    Error_Json = 1001,  //Json解析错误
    RPCFailed = 1002,  //RPC请求错误
    VarifyExpired = 1003, //验证码过期
    VarifyCodeErr = 1004, //验证码错误
    UserExist = 1005,       //用户已经存在
    PasswdErr = 1006,    //密码错误
    EmailNotMatch = 1007,  //邮箱不匹配
    PasswdUpFailed = 1008,  //更新密码失败
    PasswdInvalid = 1009,   //密码更新失败
    TokenInvalid = 1010,   //Token失效
    UidInvalid = 1011,  //uid无效
    FileNotExists = 1012, //文件不存在
    FileSaveFailed = 1013, //文件保存失败
};


#define USERIPPREFIX  "uip_"
#define USERTOKENPREFIX  "utoken_"
#define IPCOUNTPREFIX  "ipcount_"
#define USER_BASE_INFO "ubaseinfo_"
#define LOGIN_COUNT  "logincount"
#define NAME_INFO  "nameinfo_"

class Defer {
public:
    Defer(std::function<void()> f): _func(f) {}
    ~Defer() {
        _func();
    }

private:
    std::function<void()> _func;
};

#endif // CONST_H
