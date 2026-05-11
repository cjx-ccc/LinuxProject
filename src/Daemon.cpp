#include"Daemon.h"


bool Daemon::createDaemon(){
    pid_t pid=fork();
    if(pid<0){
        LOG_FATAL();
        return false;
    }
    else if(pid>0){
        exit(0);
    }

    if(setsid()<0){
        LOG_FATAL();
        return false;
    }

    signal(SIGCHLD,SIG_IGN);

    pid=fork();
    if(pid<0){
        LOG_FATAL();
        return false;
    }
    else if(pid>0){
        exit(0);
    }

    if(chdir("/")<0){
        LOG_WARN();
    }

    umask(0);

    int fd=open("/dev/null",O_RDWR);
    if(fd>=0){
        dup2(fd,STDIN_FILENO);
        dup2(fd,STDOUT_FILENO);
        dup2(fd,STDERR_FILENO);
        if(fd>2) close(fd);
    }

    m_isDaemon.store(true);
    LOG_INFO();
    return true;
}