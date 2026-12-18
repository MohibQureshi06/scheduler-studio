#include"modules.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/time.h>
#include <signal.h>
#include <cerrno>
#include <cstdio>

static std::atomic<int> alarmTicks{0};
static void sigalrmHandler(int) { alarmTicks++; }

M2AlgoController::M2AlgoController(QObject *parent) : QObject(parent) {
    pthread_mutex_init(&mlfqMutex, nullptr);
    sem_init(&arrivalSem, 0, 0);
    signal(SIGPIPE, SIG_IGN);
}

M2AlgoController::~M2AlgoController() {
    stopEngine();
    pthread_mutex_destroy(&mlfqMutex);
    sem_destroy(&arrivalSem);
}

void M2AlgoController::startEngine(bool useAging) {
    if (running) return;
    agingMode = useAging;
    running = true;
    paused = false;

    struct sigaction sa{};
    sa.sa_handler = sigalrmHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGALRM, &sa, nullptr);

    struct itimerval timer{};
    timer.it_value.tv_sec = 1;
    timer.it_interval.tv_sec = 1;
    setitimer(ITIMER_REAL, &timer, nullptr);

    pthread_t ageTid;
    pthread_create(&ageTid, nullptr, agingThreadFunc, this);
    pthread_detach(ageTid);

    pthread_create(&schedTid, nullptr, schedulerThreadFunc, this);
}

void M2AlgoController::stopEngine() {
    if (!running) return;
    running = false;
    struct itimerval stopTimer{};
    setitimer(ITIMER_REAL, &stopTimer, nullptr);
    pthread_join(schedTid, nullptr);
}

void M2AlgoController::setPaused(bool p) {
    paused = p;
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    sigprocmask(p ? SIG_BLOCK : SIG_UNBLOCK, &set, nullptr);
}

void* M2AlgoController::agingThreadFunc(void* arg) {
    auto* self = static_cast<M2AlgoController*>(arg);
    int lastTick = 0;
    while (self->running) {
        int cur = alarmTicks.load();
        if (cur > lastTick && !self->paused && self->agingMode) {
            lastTick = cur;
            pthread_mutex_lock(&self->mlfqMutex);
            if (!self->queues[2].isEmpty()) {
                ProcessInfo promoted = self->queues[2].takeFirst();
                promoted.priority = 1;
                self->queues[1].append(promoted);
                emit self->agingEvent(QString("Aged PID %1 from Q2 to Q1").arg(promoted.pid));
            }
            pthread_mutex_unlock(&self->mlfqMutex);
        }
        usleep(200000);
    }
    return nullptr;
}

void* M2AlgoController::schedulerThreadFunc(void* arg) {
    auto* self = static_cast<M2AlgoController*>(arg);
    int inFd = open(FIFO_M1_M2, O_RDONLY | O_NONBLOCK);
    int outFd = open(FIFO_M2_M3, O_WRONLY | O_NONBLOCK);
    int processed = 0;

    while (self->running) {
        if (self->paused) {
            usleep(100000);
            continue;
        }
        ProcessInfo p;
        if (inFd != -1 && read(inFd, &p, sizeof(ProcessInfo)) == sizeof(ProcessInfo)) {
            int qIdx = qBound(0, p.priority - 1, 2);
            pthread_mutex_lock(&self->mlfqMutex);
            self->queues[qIdx].append(p);
            emit self->mlfqUpdated(self->queues[0].size(), self->queues[1].size(), self->queues[2].size());
            pthread_mutex_unlock(&self->mlfqMutex);
            sem_post(&self->arrivalSem);
        }

        if (sem_trywait(&self->arrivalSem) == 0) {
            pthread_mutex_lock(&self->mlfqMutex);
            ProcessInfo next{};
            bool found = false;
            for (int q = 0; q < 3; q++) {
                if (!self->queues[q].isEmpty()) {
                    next = self->queues[q].takeFirst();
                    found = true;
                    break;
                }
            }
            emit self->mlfqUpdated(self->queues[0].size(), self->queues[1].size(), self->queues[2].size());
            pthread_mutex_unlock(&self->mlfqMutex);

            if (found) {
                processed++;
                emit self->responseGraphPoint(processed, 2.5 + processed * 0.4);
                if (outFd == -1) outFd = open(FIFO_M2_M3, O_WRONLY | O_NONBLOCK);
                if (outFd != -1 && write(outFd, &next, sizeof(ProcessInfo)) == -1 && errno == EPIPE) {
                    emit self->logMessage("[] EPIPE detected on > FIFO; closing gracefully.");
                    close(outFd);
                    outFd = -1;
                }
            }
        }
        usleep(150000);
    }
    if (inFd != -1) close(inFd);
    if (outFd != -1) close(outFd);
    return nullptr;
}
