#include "Server.h"
using namespace std;

//服务器端类成员函数
//服务器端类构造函数
Server::Server()
{
    //初始化服务器地址和端口
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET,SERVER_IP,&serverAddr.sin_addr.s_addr);

    //初始化socket  
    listener = 0;

    //初始化epfd
    epfd = 0;
    monitor_fd = -1;
}

void Server::LogToMonitor(const char* msg)
{
    if (monitor_fd > 0)
    {
        write(monitor_fd, msg, strlen(msg));
    }
}

//初始化服务端并启动监听
void Server::Init()
{
    cout << "============================================" << endl;
    cout << "[进程信息] 服务端主进程启动, PID: " << getpid() << ", 父进程PPID: " << getppid() << endl;
    cout << "============================================" << endl;
    cout << "[交互过程] 初始化服务端..." << endl;
    
    // 尝试连接监控进程：以非阻塞只写模式打开 FIFO
    monitor_fd = open("/tmp/chatroom_monitor_fifo", O_WRONLY | O_NONBLOCK);
    if (monitor_fd > 0) {
        cout << "[交互过程] 已识别到系统本地的监控进程 FIFO 载入，当前 FD: " << monitor_fd << endl;
    } else {
        cout << "[进程信息] 未检测到名为 chatroom_monitor 的监控程序介入运行..." << endl;
    }

    //创建监听socket
    listener = socket(AF_INET,SOCK_STREAM,0);
    if(listener<0)
    {
        perror("socket error: ");
        exit(1);
    }

    //绑定地址
    if(bind(listener,(struct sockaddr*)&serverAddr,sizeof(serverAddr))<0)
    {
        perror("bind error: ");
        exit(1);
    }
    
    //监听
    int ret = listen(listener,5);
    if(ret<0)
    {
        perror("listen error: ");
        exit(1);
    }

    cout<<"开始监听: "<<SERVER_IP<<endl;

    //在内核中创建事件表  epfd是一个句柄(红黑树的树根)
    epfd = epoll_create(EPOLL_SIZE);
    if(epfd<0)
    {
        perror("epoll_create error: ");
        exit(1);
    }

    cout<<"[交互过程] 服务端开始监听，监听套接字FD: "<<listener<<", epoll实例FD: "<<epfd<<endl;
    LogToMonitor("\033[36m[OS 监控]\033[0m: 服务端创建了监听套接字 FD 并加入了 epoll 树监听。\n");

    //往事件表里添加监听事件
    addfd(epfd,listener,false);      
}

//关闭服务，清理并关闭文件描述符
void Server::Close()
{
    close(listener);        //关闭listener

    close(epfd);            //关闭epfd
    
    if (monitor_fd > 0)
    {
        close(monitor_fd);  // 关闭命名管道的写端
    }
}

//发送广播给所有客户端
int Server::SendBroadcastMessage(int clientfd)
{
    Msg msg;
        
    //接受新消息
    cout<<"[交互过程] epoll触发，从客户端(clientID = "<<clientfd<<")接收到数据"<<endl;
    
    char log_msg[200];
    sprintf(log_msg, "\033[33m[OS 监控]\033[0m: epoll 检测到 Socket FD %d 变成可读状态，内核返回数据字节\n", clientfd);
    LogToMonitor(log_msg);

    if(!RecvMsgPacket(clientfd,msg))
    {
        close(clientfd);
        clients_list.remove(clientfd);
        cout<<"ClientID = "<<clientfd<<" close"<<endl;
        cout<<"now there are "<<clients_list.size()<<" client in the chat room"<<endl;
        return 0;
    }

    //判断接受到的信息是私聊还是群聊
    msg.fromID = clientfd;
    if(msg.content[0]=='\\'&&isdigit(msg.content[1]))
    {
        msg.type = 1;
        msg.toID = msg.content[1] - '0';
        memmove(msg.content, msg.content+2, sizeof(msg.content) - 2);
    }else
    {
        msg.type = 0;
    }

    //如果客户端关闭了连接
    //发送广播消息给所有客户端
    //判断聊天室是否还有其它客户端
    if(clients_list.size()==1)
    {
        //发送提示消息
        strcpy(msg.content, CAUTION);
        if(!SendMsgPacket(clientfd,msg))
            return -1;
        return 1;
    }
    
    //存放格式化后的信息
    char format_message[BUF_SIZE];

    //群聊
    if(msg.type == 0)
    {   
        //格式化发送的消息内容
        sprintf(format_message,SERVER_MESSAGE,clientfd,msg.content);
        memcpy(msg.content,format_message,BUF_SIZE);
        
        //遍历客户端列表依次发送消息，需要判断不要给来源客户端发
        list<int>::iterator it;
        for(it = clients_list.begin();it!=clients_list.end();it++)
        {
            if(*it != clientfd)
            {
                if(!SendMsgPacket(*it,msg))
                    return -1;
            }

        }
    }

    //私聊
    if(msg.type == 1)
    {
        bool private_offline = true;
        sprintf(format_message,SERVER_PRIVATE_MESSAGE,clientfd,msg.content);
        memcpy(msg.content,format_message,BUF_SIZE);
        
        //遍历客户端列表发送对应消息，需要判断不要给来源客户端发
        list<int>::iterator it;
        for(it = clients_list.begin();it!=clients_list.end();it++)
        {
            if(*it == msg.toID)
            {
                private_offline = false;
                if(!SendMsgPacket(*it,msg))
                    return -1;
            }
        }

        //如果私聊对象不在线
        if(private_offline)
        {
            sprintf(format_message,SERVER_PRIVATE_ERROR_MESSAGE,msg.toID);
            memcpy(msg.content,format_message,BUF_SIZE);
            if(!SendMsgPacket(msg.fromID,msg))
                return -1;
        }
    }
    return 1;
}

//启动服务端
void Server::Start()
{
    //epoll 事件队列
    static struct epoll_event events[EPOLL_SIZE];

    //初始化服务端
    Init();

    //主循环
    while(1)
    {
        //epoll_events_count表示就绪事件的数目
        int epoll_events_count = epoll_wait(epfd,events,EPOLL_SIZE,-1);
        if(epoll_events_count<0)
        {
            perror("epoll_wait error: ");
            break;
        }
        
        cout<<"epoll_events_count = "<<epoll_events_count<<endl;
        
        //处理epoll_events_count个就绪事件
        for(int i = 0;i<epoll_events_count;i++)
        {   
            int sockfd = events[i].data.fd;
            
            //新用户连接
            if(sockfd == listener)
            {
                struct sockaddr_in client_addr;
                socklen_t client_addr_len = sizeof(client_addr);
                char client_IP[BUFSIZ];
                int clientfd = accept(listener,(struct sockaddr*)&client_addr,&client_addr_len);
                cout<<"[交互过程] 接收到新客户端连接, 分配子套接字 clientfd: "<<clientfd<<", 来源IP: "<<inet_ntop(AF_INET,&client_addr.sin_addr.s_addr,client_IP,sizeof(client_IP))<<" : "<<ntohs(client_addr.sin_port)<<endl;
                
                addfd(epfd,clientfd,false);

                //服务端用list保存用户连接
                clients_list.push_back(clientfd);
                cout<<"Add new clientfd = "<<clientfd<<" to poll"<<endl;
                cout<<"Now there are "<<clients_list.size()<<"clients in the chat room!"<<endl;
                
                char conn_msg[200];
                sprintf(conn_msg, "\033[32m[OS 监控]\033[0m: 三次握手成功，分配给新用户一个会话 FD: %d，当前总用户节点 %zu 个\n", clientfd, clients_list.size());
                LogToMonitor(conn_msg);

                //服务端发送欢迎信息
                cout<<"[交互过程] 服务端发送欢迎信息给 clientfd: "<<clientfd<<endl;
                Msg welcome_msg;
                memset(&welcome_msg,0,sizeof(welcome_msg));
                welcome_msg.type = 0;
                welcome_msg.fromID = 0;
                welcome_msg.toID = clientfd;
                sprintf(welcome_msg.content,SERVER_WELCOME,clientfd);
                if(!SendMsgPacket(clientfd,welcome_msg))
                {
                    perror("send error: ");
                    Close();
                    exit(1);
                }

            }
            //处理用户发来的信息并广播，使其他用户收到信息
            else
            {
                int ret = SendBroadcastMessage(sockfd);
                if(ret<0)
                {
                    perror("error: ");
                    Close();
                    exit(1);
                }
            }
        }       
    }
    //关闭服务
    Close();
}
