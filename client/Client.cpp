#include"Client.h"

using namespace std;

//客户端类成员函数
//客户端类构造函数
Client::Client()
{
	//初始化要连接的服务器地址和端口
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(SERVER_PORT);
	inet_pton(AF_INET,SERVER_IP,&serverAddr.sin_addr.s_addr);
	
	//初始化socket
	sock = 0;

	//初始化进程号
	pid = 0;

	//客户端状态
	isClientwork = true;

	//epoll fd
	epfd = 0;
}

//连接服务器
void Client::Connect()
{
	cout<<"连接到服务端: "<<SERVER_IP<<" : "<<SERVER_PORT<<endl;
	
	//创建socket
	sock = socket(AF_INET,SOCK_STREAM,0);
	if(sock<0)
	{
		perror("socker error: ");
		exit(1);
	}
	
	//连接服务端
	if(connect(sock,(struct sockaddr*)&serverAddr,sizeof(serverAddr))<0)
	{
		perror("connect error: ");
		exit(1);
	}

	//创建管道，其中fd[0]用于父进程读，fd[1]用于子进程写
	if(pipe(pipe_fd)<0)
	{
		perror("pipe error:");
		exit(1);
	}
	cout << "[进程信息] 成功创建进程内通信无名管道, 读端(父进程监听)FD=" << pipe_fd[0] << ", 写端(子进程写入)FD=" << pipe_fd[1] << endl;

	//创建epoll
	epfd = epoll_create(EPOLL_SIZE);

	if(epfd<0)
	{
		perror("epoll_create error:");
		exit(1);
	}

	//将sock和管道读端描述符都添加到内核事件表中
	addfd(epfd,sock,false);
	addfd(epfd,pipe_fd[0],false);
}

//断开连接，清理并关闭文件描述符
void Client::Close()
{
	if(pid)
	{
		//关闭父进程的管道和sock
		close(pipe_fd[0]);
		close(sock);
	}else{
		//关闭子进程的管道
		close(pipe_fd[1]);
	}
}

//启动客户端
void Client::Start()
{
	//epoll 事件队列
	static struct epoll_event events[2];

	//连接服务器
	Connect();

	cout<<"\n============================================"<<endl;
	cout<<"[进程信息] 终端客户端主进程启动, PID: "<<getpid()<<", PPID: "<<getppid()<<endl;
	cout<<"============================================\n"<<endl;

	//创建子进程
	pid = fork();
	
	//如果子进程失败则退吹
	if(pid<0)
	{
		perror("fork error: ");
		close(sock);
		exit(1);
	}else if(pid == 0)
	{
		//进入子进程执行流程
		//子进程负责写入管道，因此先关闭读端
		close(pipe_fd[0]);
		
		cout << "[进程信息] 子进程启动成功，PID: " << getpid() << " (任务：负责接收用户屏幕输入，并通过管道写端 FD:" << pipe_fd[1] << " 传输给父进程)" << endl;
		//输入exit可以退出聊天室
		cout<<"输入 'exit' 可以退出聊天室！"<<endl;
		cout<<"输入 '\\ + 目标ID' 进行私聊"<<endl;
	
		//如果客户端运行正常则不断读取输入发送给服务端
		while(isClientwork)
		{
			//清空结构体
			memset(msg.content,0,sizeof(msg.content));
			fgets(msg.content,BUF_SIZE,stdin);
			
			//如果客户输入exit,退出
			if(strncasecmp(msg.content,EXIT,strlen(EXIT))==0)
				isClientwork = 0;
			else	//子进程将信息写入管道
			{	
				if(!SendMsgPacket(pipe_fd[1],msg))
				{
					perror("fork error: ");
					exit(1);
				}
				cout << "[交互过程] 子进程(PID:"<<getpid()<<")读取键盘输入成功，已写入管道FD:"<<pipe_fd[1]<<endl;
			}
		}	
	}else
	{
		//pid>0 父进程
		//父进程负责读管道数据,因此先关闭写端
		close(pipe_fd[1]);
		
		cout << "[进程信息] 父进程(PID: " << getpid() << ") 初始化完毕 (任务：监听 服务端Socket FD:" << sock << " 和 本地管道读取端 FD:" << pipe_fd[0] << ")" << endl;

		//主循环epoll_wait
		while(isClientwork)
		{
			int epoll_events_count = epoll_wait(epfd,events,2,-1);

			//处理就绪事件
			for(int i = 0;i<epoll_events_count;i++)
			{
				//服务端发来消息
				if(events[i].data.fd == sock)
				{
					cout<<"[交互过程] 父进程(PID:"<<getpid()<<") 监听到服务端 Socket(FD:"<<sock<<") 有数据可读"<<endl;
					if(!RecvMsgPacket(sock,msg))
					{
						cout<<"服务端已关闭连接: "<<sock<<endl;
						close(sock);
						isClientwork = 0;
					}else
						cout<<msg.content<<endl;
				}
				//子进程写入事件发生，父进程处理并发送服务端
				else
				{
					cout<<"[交互过程] 父进程(PID:"<<getpid()<<") 监听到子进程在 本地管道(FD:"<<events[i].data.fd<<") 写入了数据"<<endl;
					if(!RecvMsgPacket(events[i].data.fd,msg))
						isClientwork = 0;
					else
					{
						cout<<"[交互过程] 父进程读取管道数据完毕，即将向服务端 Socket(FD:"<<sock<<") 转发该消息..."<<endl;
						//将从管道中读取的消息按实际长度发送给服务端
						if(!SendMsgPacket(sock,msg))
						{
							perror("send error: ");
							isClientwork = 0;
						}
					}
				}
			}//for
		}//while
	}
	Close();         //退出进程
}
