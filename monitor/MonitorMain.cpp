#include <iostream>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <cstring>

using namespace std;

#define FIFO_NAME "/tmp/chatroom_monitor_fifo"

int main()
{
    cout << "\n========================================================" << endl;
    cout << " [OS 进程监控面板] 监控进程启动，PID: " << getpid() << endl;
    cout << "========================================================\n" << endl;
    cout << "正在初始化本地命名管道 (Named Pipe/FIFO)..." << endl;

    // 创建命名管道 (如果不存在)
    if (access(FIFO_NAME, F_OK) == -1)
    {
        if (mkfifo(FIFO_NAME, 0666) < 0)
        {
            perror("mkfifo error");
            return 1;
        }
    }

    cout << "本地命名管道创建成功 (" << FIFO_NAME << ")" << endl;
    cout << "等待服务端进程 (chatroom_server) 接入传输实时交互数据...\n" << endl;

    // 阻塞式打开管道读端：只有当服务端打开写端时才会往下执行
    int fd = open(FIFO_NAME, O_RDONLY);
    if (fd < 0)
    {
        perror("open fifo error");
        return 1;
    }

    cout << "\n>>> 服务端进程已成功接入！开始实时监控底层进程交互与状态流转 <<<\n" << endl;

    char buf[1024];
    while (true)
    {
        memset(buf, 0, sizeof(buf));
        int ret = read(fd, buf, sizeof(buf) - 1);
        if (ret > 0)
        {
            // 输出收到的带有颜色的终端信息
            cout << buf;
        }
        else if (ret == 0)
        {
            cout << "\n[系统提示] 与服务端的管道写端已断开，服务端可能已关闭。监控结束。" << endl;
            break;
        }
    }

    close(fd);
    unlink(FIFO_NAME); // 清理管道文件
    return 0;
}