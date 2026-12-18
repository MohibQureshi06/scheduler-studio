#ifndef MODULES_H
#define MODULES_H

#include <QObject>
#include <QString>
#include <QVector>
#include <pthread.h>
#include <semaphore.h>
#include <atomic>
#include "common.h"
Q_DECLARE_METATYPE(ProcessInfo)
Q_DECLARE_METATYPE(CpuLoadStats)

class M1SimController : public QObject {
    Q_OBJECT
public:
    explicit M1SimController(QObject *parent = nullptr);
    ~M1SimController();
    void startSimulation(int procCount, bool roundRobin);
    void stopSimulation();
    void setPaused(bool paused);

signals:
    void ganttSliceReady(int pid, int startTick, int duration, QString algo);
    void processQueued(ProcessInfo proc);
    void statsUpdated(int procCount, double avgWait);
    void logMessage(QString msg);

private:
    static void* clockThreadFunc(void* arg);
    static void* readerThreadFunc(void* arg);
    static void* loggerThreadFunc(void* arg);

    pthread_t clockTid, readerTid;
    pthread_mutex_t queueMutex;
    sem_t queueSem;
    QVector<ProcessInfo> readyQueue;
    std::atomic<bool> running{false};
    std::atomic<bool> paused{false};
    int simTick{0};
    bool useRR{false};
};

class M2AlgoController : public QObject {
    Q_OBJECT
public:
    explicit M2AlgoController(QObject *parent = nullptr);
    ~M2AlgoController();
    void startEngine(bool useAging);
    void stopEngine();
    void setPaused(bool paused);

signals:
    void mlfqUpdated(int q0, int q1, int q2);
    void agingEvent(QString msg);
    void responseGraphPoint(int procCount, double avgResponse);
    void logMessage(QString msg);

private:
    static void* schedulerThreadFunc(void* arg);
    static void* agingThreadFunc(void* arg);

    pthread_t schedTid;
    pthread_mutex_t mlfqMutex;
    sem_t arrivalSem;
    QVector<ProcessInfo> queues[3];
    std::atomic<bool> running{false};
    std::atomic<bool> paused{false};
    bool agingMode{true};
};

class M3BalancerController : public QObject {
    Q_OBJECT
public:
    explicit M3BalancerController(QObject *parent = nullptr);
    ~M3BalancerController();
    void startBalancer(bool leastLoaded);
    void stopBalancer();
    void injectOverload(int jobs);

signals:
    void cpuLoadUpdated(int cpuId, int jobs, double util);
    void jobMoved(QString msg);
    void imbalanceGraphPoint(int totalJobs, double stdDev);
    void pauseExperimentPoint(double pauseSec, double completionSec);
    void logMessage(QString msg);

private:
    static void* cpuThreadFunc(void* arg);
    static void* balancerThreadFunc(void* arg);

    pthread_t cpuTids[4], balTid;
    pthread_mutex_t loadMutex;
    sem_t cpuSems[4];
    int cpuJobs[4]{0, 0, 0, 0};
    std::atomic<bool> running{false};
    bool leastLoadedMode{true};
};

#endif
