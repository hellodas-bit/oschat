//公共头文件，包括所有需要的宏以及socket网络编程头文件，以及消息结构体(用来表示消息类别等)
//公共头文件，包括所有需要的宏以及socket网络编程头文件，以及消息结构体(用来表示消息类别等)
#ifndef __COMMON_H__
#define __COMMON_H__

#include<iostream>
#include<stdio.h>
#include<stdlib.h>
#include<sys/socket.h>
#include<unistd.h>
#include<sys/epoll.h>
#include<fcntl.h>
#include<arpa/inet.h>
#include<list>
#include<string.h>
#include<errno.h>
#include<stdint.h>

//默认服务器端IP地址
#define SERVER_IP "127.0.0.1"

//服务器端口号
#define SERVER_PORT 7001

//epoll支持的最大句柄数(建议数)
#define EPOLL_SIZE 5000

//缓冲区大小(65535)
#define BUF_SIZE 0XFFFF

//新用户登录后的欢迎信息
#define SERVER_WELCOME "欢迎加入聊天室！你的聊天ID是：%d"

//其他用户收到消息的前缀
#define SERVER_MESSAGE "客户端 %d 说 >> %s"
#define SERVER_PRIVATE_MESSAGE "客户端 %d 私信你说 >> %s"
#define SERVER_PRIVATE_ERROR_MESSAGE "客户端 %d 还不在线哦~"

//退出系统
#define EXIT "EXIT"

//提醒你是聊天室中唯一的客户
#define CAUTION "当前聊天室只有你一个人！"

//定义信息结构，在服务端和客户端之间传送
struct Msg
{
	int type;             //消息类别
	int fromID;           //发送方FD
	int toID;             //接收方FD
	char content[BUF_SIZE];      //文字信息
};

struct MsgPacketHeader
{
	int type;
	int fromID;
	int toID;
	uint32_t contentLen;
};

//注册新的fd到epollfd中
//参数enable_et表示是否启用ET模式，如果为true则启用，否则使用LT模式
static void addfd(int epollfd,int fd,bool enable_et)
{
	struct epoll_event ev;
	ev.data.fd = fd;
	ev.events = EPOLLIN;
	if(enable_et)
		ev.events = EPOLLIN|EPOLLET;
	epoll_ctl(epollfd,EPOLL_CTL_ADD,fd,&ev);
	printf("fd added to epoll!\n\n");
}

static bool writeAll(int fd,const void* data,size_t size)
{
	const char* buffer = static_cast<const char*>(data);
	while(size > 0)
	{
		ssize_t written = write(fd,buffer,size);
		if(written < 0)
		{
			if(errno == EINTR)
				continue;
			return false;
		}
		buffer += written;
		size -= static_cast<size_t>(written);
	}
	return true;
}

static bool readAll(int fd,void* data,size_t size)
{
	char* buffer = static_cast<char*>(data);
	while(size > 0)
	{
		ssize_t readBytes = read(fd,buffer,size);
		if(readBytes == 0)
			return false;
		if(readBytes < 0)
		{
			if(errno == EINTR)
				continue;
			return false;
		}
		buffer += readBytes;
		size -= static_cast<size_t>(readBytes);
	}
	return true;
}

static size_t MsgContentLength(const Msg& msg)
{
	return strnlen(msg.content,BUF_SIZE);
}

static bool SendMsgPacket(int fd,const Msg& msg)
{
	MsgPacketHeader header;
	header.type = msg.type;
	header.fromID = msg.fromID;
	header.toID = msg.toID;
	header.contentLen = static_cast<uint32_t>(MsgContentLength(msg) + 1);
	if(header.contentLen > BUF_SIZE)
		return false;
	if(!writeAll(fd,&header,sizeof(header)))
		return false;
	return writeAll(fd,msg.content,header.contentLen);
}

static bool RecvMsgPacket(int fd,Msg& msg)
{
	MsgPacketHeader header;
	if(!readAll(fd,&header,sizeof(header)))
		return false;
	if(header.contentLen > BUF_SIZE)
		return false;
	memset(&msg,0,sizeof(msg));
	msg.type = header.type;
	msg.fromID = header.fromID;
	msg.toID = header.toID;
	if(!readAll(fd,msg.content,header.contentLen))
		return false;
	msg.content[BUF_SIZE - 1] = '\0';
	return true;
}

#endif
