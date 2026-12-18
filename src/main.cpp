#include <QApplication>
#include <QMainWindow>
#include <QTabWidget>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QTextEdit>
#include <QProgressBar>
#include <QTableWidget>
#include <QHeaderView>
#include <QSocketNotifier>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include <sys/stat.h>
#include <sys/socket.h>
#include <unistd.h>
#include <signal.h>
#include <cstdio>
#include "modules.h"
QT_CHARTS_USE_NAMESPACE

static int sigintFd[2];

static void sigintHandler(int) {
    char a = 1;
    if (write(sigintFd[0], &a, sizeof(a)) == -1) {}
}

static void cleanupResources() {
    unlink(FIFO_M1_M2);
    unlink(FIFO_M2_M3);
    unlink(FIFO_M3_M1);
}

int main(int argc, char *argv[]) {
    setpgid(0, 0);

    mkfifo(FIFO_M1_M2, 0666);
    mkfifo(FIFO_M2_M3, 0666);
    mkfifo(FIFO_M3_M1, 0666);

    QApplication app(argc, argv);
    

    /* COLORFUL_THEME */

qRegisterMetaType<ProcessInfo>("ProcessInfo");
    qRegisterMetaType<CpuLoadStats>("CpuLoadStats");

    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sigintFd) == 0) {
        struct sigaction sa{};
        sa.sa_handler = sigintHandler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = SA_RESTART;
        sigaction(SIGINT, &sa, nullptr);
    }

    M1SimController m1;
    M2AlgoController m2;
    M3BalancerController m3;

    QMainWindow win;
    win.setWindowTitle("Scheduler Studio — OS Final Project (G2)");
    win.resize(1100, 720);

    auto *central = new QWidget(&win);
    auto *rootLayout = new QVBoxLayout(central);

    auto *ctrlBar = new QHBoxLayout();
    auto *btnStartAll = new QPushButton("Start Full Simulation Pipeline");
    auto *btnPause = new QPushButton("Pause All");
    auto *btnResume = new QPushButton("Resume All");
    auto *btnStop = new QPushButton("Stop All");
    auto *statusLbl = new QLabel("Status: IDLE");
    statusLbl->setStyleSheet("font-weight: bold; padding: 4px;");

    ctrlBar->addWidget(btnStartAll);
    ctrlBar->addWidget(btnPause);
    ctrlBar->addWidget(btnResume);
    ctrlBar->addWidget(btnStop);
    ctrlBar->addStretch();
    ctrlBar->addWidget(statusLbl);
    rootLayout->addLayout(ctrlBar);

    auto *tabs = new QTabWidget();

    // TAB 1:  Simulator Core
    auto *tab1 = new QWidget();
    auto *t1Layout = new QVBoxLayout(tab1);
    auto *t1Btns = new QHBoxLayout();
    auto *btnFcfs = new QPushButton("Run FCFS (10 Procs)");
    auto *btnRr = new QPushButton("Run Round Robin (10 Procs)");
    t1Btns->addWidget(btnFcfs);
    t1Btns->addWidget(btnRr);
    t1Btns->addStretch();
    t1Layout->addLayout(t1Btns);

    auto *ganttView = new QTextEdit();
    ganttView->setReadOnly(true);
    ganttView->setMaximumHeight(110);
    ganttView->setPlaceholderText("Live Gantt Chart slices appear here...");
    t1Layout->addWidget(ganttView);

    auto *procTable = new QTableWidget(0, 4);
    procTable->setHorizontalHeaderLabels({"PID","Arrival","Burst","Priority"});
    procTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    procTable->setMaximumHeight(160);
    t1Layout->addWidget(procTable);

    auto *waitSeries = new QLineSeries();
    waitSeries->setName("Avg Waiting Time");
    auto *waitChart = new QChart();
    waitChart->addSeries(waitSeries);
    waitChart->createDefaultAxes();
    waitChart->setTitle("Processes vs. Avg Waiting Time");
    t1Layout->addWidget(new QChartView(waitChart));
    tabs->addTab(tab1,"Simulator Core");

    // TAB 2:  Advanced Algorithms
    auto *tab2 = new QWidget();
    auto *t2Layout = new QVBoxLayout(tab2);
    auto *mlfqLbl = new QLabel("MLFQ Queues — Q0 (High): 0 | Q1 (Med): 0 | Q2 (Low): 0");
    mlfqLbl->setStyleSheet("font-weight: bold; font-size: 13px;");
    t2Layout->addWidget(mlfqLbl);

    auto *agingLog = new QTextEdit();
    agingLog->setReadOnly(true);
    agingLog->setMaximumHeight(140);
    agingLog->setPlaceholderText("SIGALRM Aging & EPIPE events appear here...");
    t2Layout->addWidget(agingLog);

    auto *respSeries = new QLineSeries();
    respSeries->setName("Avg Response Time");
    auto *respChart = new QChart();
    respChart->addSeries(respSeries);
    respChart->createDefaultAxes();
    respChart->setTitle("Processes vs. Avg Response Time");
    t2Layout->addWidget(new QChartView(respChart));
    tabs->addTab(tab2,"Adv. Algorithms");

    // TAB 3:  Load Balancer
    auto *tab3 = new QWidget();
    auto *t3Layout = new QVBoxLayout(tab3);
    QProgressBar *cpuBars[4];
    for (int i = 0; i < 4; i++) {
        auto *row = new QHBoxLayout();
        row->addWidget(new QLabel(QString("CPU %1:").arg(i)));
        cpuBars[i] = new QProgressBar();
        cpuBars[i]->setRange(0, 100);
        cpuBars[i]->setFormat("%v% (%p%)");
        row->addWidget(cpuBars[i]);
        t3Layout->addLayout(row);
    }

    auto *t3Btns = new QHBoxLayout();
    auto *btnOverload = new QPushButton("Inject 8 Jobs to CPU 0 (Test SIGUSR1)");
    t3Btns->addWidget(btnOverload);
    t3Btns->addStretch();
    t3Layout->addLayout(t3Btns);

    auto *balLog = new QTextEdit();
    balLog->setReadOnly(true);
    balLog->setMaximumHeight(100);
    balLog->setPlaceholderText("Job migration logs appear here...");
    t3Layout->addWidget(balLog);

    auto *imbSeries = new QLineSeries();
    imbSeries->setName("Load Imbalance (Std-Dev)");
    auto *imbChart = new QChart();
    imbChart->addSeries(imbSeries);
    imbChart->createDefaultAxes();
    imbChart->setTitle("Jobs vs. Load Imbalance (Std-Dev)");
    t3Layout->addWidget(new QChartView(imbChart));
    tabs->addTab(tab3,"Load Balancer");

    rootLayout->addWidget(tabs);
    win.setCentralWidget(central);

    // Signal / Slot Wiring
    QObject::connect(&m1, &M1SimController::ganttSliceReady, &win,
        [&](int pid, int start, int dur, const QString &algo) {
            ganttView->insertPlainText(QString("[%1: P%2 (%3->%4)]").arg(algo).arg(pid).arg(start).arg(start + dur));
        });

    QObject::connect(&m1, &M1SimController::processQueued, &win, [&](ProcessInfo p) {
        int r = procTable->rowCount();
        procTable->insertRow(r);
        procTable->setItem(r, 0, new QTableWidgetItem(QString::number(p.pid)));
        procTable->setItem(r, 1, new QTableWidgetItem(QString::number(p.arrival_time)));
        procTable->setItem(r, 2, new QTableWidgetItem(QString::number(p.burst_time)));
        procTable->setItem(r, 3, new QTableWidgetItem(QString::number(p.priority)));
    });

    QObject::connect(&m1, &M1SimController::statsUpdated, &win, [&](int count, double avgWait) {
        waitSeries->append(count, avgWait);
        waitChart->axes(Qt::Horizontal).first()->setRange(0, count + 2);
        waitChart->axes(Qt::Vertical).first()->setRange(0, avgWait + 10);
    });

    QObject::connect(&m2, &M2AlgoController::mlfqUpdated, &win, [&](int q0, int q1, int q2) {
        mlfqLbl->setText(QString("MLFQ Queues — Q0 (High): %1 | Q1 (Med): %2 | Q2 (Low): %3").arg(q0).arg(q1).arg(q2));
    });

    QObject::connect(&m2, &M2AlgoController::agingEvent, &win, [&](const QString &msg) {
        agingLog->append(msg);
    });

    QObject::connect(&m2, &M2AlgoController::logMessage, &win, [&](const QString &msg) {
        agingLog->append(msg);
    });

    QObject::connect(&m2, &M2AlgoController::responseGraphPoint, &win, [&](int count, double avgResp) {
        respSeries->append(count, avgResp);
        respChart->axes(Qt::Horizontal).first()->setRange(0, count + 2);
        respChart->axes(Qt::Vertical).first()->setRange(0, avgResp + 10);
    });

    QObject::connect(&m3, &M3BalancerController::cpuLoadUpdated, &win, [&](int id, int jobs, double util) {
        if (id >= 0 && id < 4) {
            cpuBars[id]->setValue(static_cast<int>(util));
            cpuBars[id]->setFormat(QString("%1 jobs (%2%)").arg(jobs).arg(static_cast<int>(util)));
        }
    });

    QObject::connect(&m3, &M3BalancerController::jobMoved, &win, [&](const QString &msg) {
        balLog->append(msg);
    });

    QObject::connect(&m3, &M3BalancerController::imbalanceGraphPoint, &win, [&](int jobs, double stdDev) {
        imbSeries->append(jobs, stdDev);
        imbChart->axes(Qt::Horizontal).first()->setRange(0, jobs + 2);
        imbChart->axes(Qt::Vertical).first()->setRange(0, stdDev + 2.0);
    });

    QObject::connect(btnFcfs, &QPushButton::clicked, [&]() {
        m1.stopSimulation();
        procTable->setRowCount(0);
        ganttView->clear();
        m1.startSimulation(10, false);
        statusLbl->setText("Status: RUNNING ( FCFS)");
    });

    QObject::connect(btnRr, &QPushButton::clicked, [&]() {
        m1.stopSimulation();
        procTable->setRowCount(0);
        ganttView->clear();
        m1.startSimulation(10, true);
        statusLbl->setText("Status: RUNNING ( Round Robin)");
    });

    QObject::connect(btnStartAll, &QPushButton::clicked, [&]() {
        m3.startBalancer(true);
        m2.startEngine(true);
        m1.startSimulation(15, true);
        statusLbl->setText("Status: RUNNING FULL PIPELINE");
    });

    QObject::connect(btnPause, &QPushButton::clicked, [&]() {
        m1.setPaused(true);
        m2.setPaused(true);
        statusLbl->setText("Status: PAUSED (SIGALRM blocked)");
    });

    QObject::connect(btnResume, &QPushButton::clicked, [&]() {
        m1.setPaused(false);
        m2.setPaused(false);
        statusLbl->setText("Status: RUNNING");
    });

    QObject::connect(btnStop, &QPushButton::clicked, [&]() {
        m1.stopSimulation();
        m2.stopEngine();
        m3.stopBalancer();
        statusLbl->setText("Status: STOPPED");
    });

    QObject::connect(btnOverload, &QPushButton::clicked, [&]() {
        m3.injectOverload(8);
    });

    auto *sigNotifier = new QSocketNotifier(sigintFd[1], QSocketNotifier::Read, &app);
    QObject::connect(sigNotifier, &QSocketNotifier::activated, [&]() {
        char tmp;
        if (read(sigintFd[1], &tmp, sizeof(tmp)) == -1) {}
        m1.stopSimulation();
        m2.stopEngine();
        m3.stopBalancer();
        cleanupResources();
        app.quit();
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&]() {
        m1.stopSimulation();
        m2.stopEngine();
        m3.stopBalancer();
        cleanupResources();
    });

    
    qApp->setStyleSheet(
        "QMainWindow, QWidget { background-color: #0f172a; color: #f8fafc; font-family: 'Ubuntu', sans-serif; font-size: 13px; }"
        "QTabWidget::pane { border: 2px solid #38bdf8; border-radius: 10px; background-color: #1e293b; padding: 8px; }"
        "QTabBar::tab { background: #1e293b; color: #94a3b8; padding: 10px 20px; margin-right: 6px; border-top-left-radius: 8px; border-top-right-radius: 8px; font-weight: bold; }"
        "QTabBar::tab:selected { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ec4899, stop:0.5 #8b5cf6, stop:1 #06b6d4); color: #ffffff; }"
        "QPushButton { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10b981, stop:1 #06b6d4); color: #0f172a; border: none; border-radius: 7px; padding: 8px 16px; font-weight: bold; }"
        "QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34d399, stop:1 #22d3ee); }"
        "QGroupBox { border: 2px solid #a855f7; border-radius: 8px; margin-top: 12px; padding-top: 10px; font-weight: bold; color: #e879f9; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }"
        "QProgressBar { border: 1px solid #475569; border-radius: 6px; text-align: center; background: #0f172a; color: #ffffff; font-weight: bold; }"
        "QProgressBar::chunk { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #f59e0b, stop:0.5 #ec4899, stop:1 #8b5cf6); border-radius: 5px; }"
    );

    
    win.setStyleSheet(
        "QMainWindow, QWidget { background-color: #0f172a; color: #f8fafc; font-family: 'Ubuntu', sans-serif; font-size: 13px; }"
        "QTabWidget::pane { border: 2px solid #38bdf8; border-radius: 10px; background-color: #1e293b; padding: 8px; }"
        "QTabBar::tab { background: #1e293b; color: #94a3b8; padding: 10px 22px; margin-right: 6px; border-top-left-radius: 8px; border-top-right-radius: 8px; font-weight: bold; }"
        "QTabBar::tab:selected { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ec4899, stop:0.5 #8b5cf6, stop:1 #06b6d4); color: #ffffff; }"
        "QTabBar::tab:hover:!selected { background: #334155; color: #f8fafc; }"
        "QPushButton { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #10b981, stop:1 #06b6d4); color: #0f172a; border: none; border-radius: 7px; padding: 8px 16px; font-weight: bold; }"
        "QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #34d399, stop:1 #22d3ee); }"
        "QPushButton:pressed { background: #059669; color: #ffffff; }"
        "QGroupBox { border: 2px solid #a855f7; border-radius: 8px; margin-top: 12px; padding-top: 10px; font-weight: bold; color: #e879f9; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }"
        "QProgressBar { border: 1px solid #475569; border-radius: 6px; text-align: center; background: #0f172a; color: #ffffff; font-weight: bold; }"
        "QProgressBar::chunk { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #f59e0b, stop:0.5 #ec4899, stop:1 #8b5cf6); border-radius: 5px; }"
        "QTextEdit, QPlainTextEdit, QListWidget, QTableWidget { background-color: #0b1120; color: #e2e8f0; border: 1px solid #334155; border-radius: 6px; }"
    );

    win.show();
    return app.exec();
}
