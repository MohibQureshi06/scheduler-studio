#include "modules.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <signal.h>
#include <cstdio>
#include <cstdlib>

static void sigchldHandler(int) {
    while (waitpid(-1, nullptr, WNOHANG) > 0) {}
}

M1SimController::M1SimController(QObject *parent) : QObject(parent) {
    pthread_mutex_init(&queueMutex, nullptr);
    sem_init(&queueSem, 0, 0);
    struct sigaction sa{};
    sa.sa_handler = sigchldHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, nullptr);
}

M1SimController::~M1SimController() {
    stopSimulation();
    pthread_mutex_destroy(&queueMutex);
    sem_destroy(&queueSem);
}

void M1SimController::startSimulation(int procCount, bool roundRobin) {
    if (running) return;
    useRR = roundRobin;
    simTick = 0;
    running = true;
    paused = false;

    pthread_t logTid;
    pthread_create(&logTid, nullptr, loggerThreadFunc, this);
    pthread_detach(logTid);

    pthread_create(&readerTid, nullptr, readerThreadFunc, new std::pair<M1SimController*, int>(this, procCount));
    pthread_create(&clockTid, nullptr, clockThreadFunc, this);
}

void M1SimController::stopSimulation() {
    if (!running) return;
    running = false;
    sem_post(&queueSem);
    pthread_join(readerTid, nullptr);
    pthread_join(clockTid, nullptr);
}

void M1SimController::setPaused(bool p) { paused = p; }

void* M1SimController::loggerThreadFunc(void* arg) {
    auto* self = static_cast<M1SimController*>(arg);
    emit self->logMessage("[] Detached logger thread active.");
    return nullptr;
}

void* M1SimController::readerThreadFunc(void* arg) {
    auto* pair = static_cast<std::pair<M1SimController*, int>*>(arg);
    M1SimController* self = pair->first;
    int count = pair->second;
    delete pair;

    int pipefd[2];
    if (pipe(pipefd) == -1) return nullptr;

    pid_t pid = fork();
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        char countStr[16];
        snprintf(countStr, sizeof(countStr),"%d", count);
        execl("./gen_workload","gen_workload", countStr, nullptr);
        _exit(1);
    }

    close(pipefd[1]);
    int fifoFd = open(FIFO_M1_M2, O_WRONLY | O_NONBLOCK);

    ProcessInfo p;
    while (self->running && read(pipefd[0], &p, sizeof(ProcessInfo)) == sizeof(ProcessInfo)) {
        pthread_mutex_lock(&self->queueMutex);
        self->readyQueue.append(p);
        pthread_mutex_unlock(&self->queueMutex);
        sem_post(&self->queueSem);

        emit self->processQueued(p);
        if (fifoFd != -1) {
            write(fifoFd, &p, sizeof(ProcessInfo));
        }
    }
    close(pipefd[0]);
    if (fifoFd != -1) close(fifoFd);
    return nullptr;
}

void* M1SimController::clockThreadFunc(void* arg) {
    auto* self = static_cast<M1SimController*>(arg);
    int completed = 0;
    double totalWait = 0.0;

    while (self->running) {
        if (self->paused) {
            usleep(100000);
            continue;
        }
        if (sem_trywait(&self->queueSem) == 0) {
            pthread_mutex_lock(&self->queueMutex);
            if (!self->readyQueue.isEmpty()) {
                ProcessInfo p = self->readyQueue.takeFirst();
                pthread_mutex_unlock(&self->queueMutex);

                int slice = self->useRR ? qMin(2, p.remaining_time) : p.remaining_time;
                int wait = qMax(0, self->simTick - p.arrival_time);
                totalWait += wait;
                emit self->ganttSliceReady(p.pid, self->simTick, slice, self->useRR ?"RR":"FCFS");
                self->simTick += slice;
                p.remaining_time -= slice;

                if (p.remaining_time > 0) {
                    p.arrival_time = self->simTick;
                    pthread_mutex_lock(&self->queueMutex);
                    self->readyQueue.append(p);
                    pthread_mutex_unlock(&self->queueMutex);
                    sem_post(&self->queueSem);
                } else {
                    completed++;
                    emit self->statsUpdated(completed, totalWait / completed);
                }
            } else {
                pthread_mutex_unlock(&self->queueMutex);
            }
        }
        usleep(200000);
    }
    return nullptr;
}
