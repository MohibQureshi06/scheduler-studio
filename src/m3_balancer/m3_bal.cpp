#include"modules.h"
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <cmath>
#include <cstdlib>

static std::atomic<bool> rebalanceNeeded{false};
static void sigusr1Handler(int) { rebalanceNeeded = true; }

M3BalancerController::M3BalancerController(QObject *parent) : QObject(parent) {
    pthread_mutex_init(&loadMutex, nullptr);
    for (int i = 0; i < 4; i++) sem_init(&cpuSems[i], 0, 0);

    struct sigaction sa{};
    sa.sa_handler = sigusr1Handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &sa, nullptr);
}

M3BalancerController::~M3BalancerController() {
    stopBalancer();
    pthread_mutex_destroy(&loadMutex);
    for (int i = 0; i < 4; i++) sem_destroy(&cpuSems[i]);
}

void M3BalancerController::startBalancer(bool leastLoaded) {
    if (running) return;
    leastLoadedMode = leastLoaded;
    running = true;

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 256 * 1024);

    for (int i = 0; i < 4; i++) {
        auto* args = new std::pair<M3BalancerController*, int>(this, i);
        pthread_create(&cpuTids[i], &attr, cpuThreadFunc, args);
    }
    pthread_create(&balTid, &attr, balancerThreadFunc, this);
    pthread_attr_destroy(&attr);
}

void M3BalancerController::stopBalancer() {
    if (!running) return;
    running = false;
    for (int i = 0; i < 4; i++) sem_post(&cpuSems[i]);
    pthread_join(balTid, nullptr);
    for (int i = 0; i < 4; i++) pthread_join(cpuTids[i], nullptr);
}

void M3BalancerController::injectOverload(int jobs) {
    pthread_mutex_lock(&loadMutex);
    cpuJobs[0] += jobs;
    pthread_mutex_unlock(&loadMutex);
    for (int i = 0; i < jobs; i++) sem_post(&cpuSems[0]);
    raise(SIGUSR1);
}

void* M3BalancerController::cpuThreadFunc(void* arg) {
    auto* pair = static_cast<std::pair<M3BalancerController*, int>*>(arg);
    M3BalancerController* self = pair->first;
    int id = pair->second;
    delete pair;

    while (self->running) {
        if (sem_trywait(&self->cpuSems[id]) == 0) {
            usleep(350000);
            pthread_mutex_lock(&self->loadMutex);
            if (self->cpuJobs[id] > 0) self->cpuJobs[id]--;
            int cur = self->cpuJobs[id];
            pthread_mutex_unlock(&self->loadMutex);
            emit self->cpuLoadUpdated(id, cur, qMin(100.0, cur * 12.5));
        } else {
            usleep(150000);
        }
    }
    return nullptr;
}

void* M3BalancerController::balancerThreadFunc(void* arg) {
    auto* self = static_cast<M3BalancerController*>(arg);
    int inFd = open(FIFO_M2_M3, O_RDONLY | O_NONBLOCK);
    int feedbackFd = open(FIFO_M3_M1, O_WRONLY | O_NONBLOCK);
    int totalAssigned = 0;

    while (self->running) {
        ProcessInfo p;
        if (inFd != -1 && read(inFd, &p, sizeof(ProcessInfo)) == sizeof(ProcessInfo)) {
            pthread_mutex_lock(&self->loadMutex);
            int target = 0;
            if (self->leastLoadedMode) {
                for (int i = 1; i < 4; i++) {
                    if (self->cpuJobs[i] < self->cpuJobs[target]) target = i;
                }
            } else {
                target = rand() % 4;
            }
            self->cpuJobs[target]++;
            int curJobs = self->cpuJobs[target];
            pthread_mutex_unlock(&self->loadMutex);

            sem_post(&self->cpuSems[target]);
            totalAssigned++;
            emit self->cpuLoadUpdated(target, curJobs, qMin(100.0, curJobs * 12.5));
        }

        if (rebalanceNeeded.exchange(false)) {
            pthread_mutex_lock(&self->loadMutex);
            int maxCpu = 0, minCpu = 0;
            for (int i = 1; i < 4; i++) {
                if (self->cpuJobs[i] > self->cpuJobs[maxCpu]) maxCpu = i;
                if (self->cpuJobs[i] < self->cpuJobs[minCpu]) minCpu = i;
            }
            while (self->cpuJobs[maxCpu] - self->cpuJobs[minCpu] > 1) {
                self->cpuJobs[maxCpu]--;
                self->cpuJobs[minCpu]++;
                sem_post(&self->cpuSems[minCpu]);
                emit self->jobMoved(QString("Migrated job CPU %1 -> CPU %2").arg(maxCpu).arg(minCpu));
            }
            pthread_mutex_unlock(&self->loadMutex);
        }

        pthread_mutex_lock(&self->loadMutex);
        double mean = (self->cpuJobs[0] + self->cpuJobs[1] + self->cpuJobs[2] + self->cpuJobs[3]) / 4.0;
        double sqSum = 0.0;
        for (int i = 0; i < 4; i++) {
            double diff = self->cpuJobs[i] - mean;
            sqSum += diff * diff;
            emit self->cpuLoadUpdated(i, self->cpuJobs[i], qMin(100.0, self->cpuJobs[i] * 12.5));
            if (feedbackFd != -1) {
                CpuLoadStats st{i, self->cpuJobs[i], qMin(100.0, self->cpuJobs[i] * 12.5)};
                write(feedbackFd, &st, sizeof(CpuLoadStats));
            }
        }
        pthread_mutex_unlock(&self->loadMutex);

        if (totalAssigned > 0) {
            emit self->imbalanceGraphPoint(totalAssigned, std::sqrt(sqSum / 4.0));
        }
        usleep(250000);
    }
    if (inFd != -1) close(inFd);
    if (feedbackFd != -1) close(feedbackFd);
    return nullptr;
}
