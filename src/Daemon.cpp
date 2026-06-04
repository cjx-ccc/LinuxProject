#include "Daemon.h"
#include "Logger.h"
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <cstdlib>

bool Daemon::createDaemon()
{
    // 第一次fork，创建子进程，脱离父进程
    pid_t pid = fork();
    if(pid < 0)
    {
        LOG_FATAL("第一次fork失败，无法创建守护进程");
        return false;
    }
    else if(pid > 0)
    {
        // 父进程直接退出
        exit(0);
    }

    // 子进程创建新会话，成为会话组长，脱离终端
    if(setsid() < 0)
    {
        LOG_FATAL("setsid失败，无法创建会话");
        return false;
    }

    // 忽略SIGCHLD信号，避免子进程僵尸
    signal(SIGCHLD, SIG_IGN);

    // 第二次fork，彻底脱离终端控制，禁止进程重新打开终端
    pid = fork();
    if(pid < 0)
    {
        LOG_FATAL("第二次fork失败");
        return false;
    }
    else if(pid > 0)
    {
        // 第一次子进程退出，留下第二次的子进程作为最终守护进程
        exit(0);
    }

    // 修改工作目录为根目录，避免占用挂载目录
    if(chdir("/") < 0)
    {
        LOG_WARN("修改工作目录到根目录失败");
    }

    // 设置文件权限掩码
    umask(0);

    // 重定向标准输入、输出、错误到/dev/null，彻底脱离终端
    int fd = open("/dev/null", O_RDWR);
    if(fd >= 0)
    {
        dup2(fd, STDIN_FILENO);
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        if(fd > 2) close(fd);
    }

    m_isDaemon.store(true);
    LOG_INFO("守护进程创建成功，PID：%d", getpid());
    return true;
}