#include "hthread.h"
#include "htime.h"

HTHREAD_ROUTINE(test_thread1) {
    int cnt = 10;
    while (cnt-- > 0) {
        printf("tid=%ld time=%llums\n", hv_gettid(), gettimeofday_ms());
        hv_msleep(100);
    }
    return 0;
}

class TestThread2 : public HThread {
protected:
    virtual void run() {
        int cnt = 10;
        while (cnt-- > 0) {
            printf("tid=%ld time=%llums\n", hv_gettid(), gettimeofday_ms());
            hv_msleep(100);
        }
    }
};

class TestThread3 : public HThread {
protected:
    virtual bool doPrepare() {
        printf("doPrepare\n");
        return true;
    }

    virtual void doTask() {
        printf("tid=%ld time=%llums\n", hv_gettid(), gettimeofday_ms());
    }

    virtual bool doFinish() {
        printf("doFinish\n");
        return true;
    }
};

// stop() is called while doPrepare() is still running
class TestThread4 : public HThread {
public:
    TestThread4() : stopping(false) {}
    std::atomic<bool> stopping;

protected:
    virtual bool doPrepare() {
        while (!stopping || status != STOP) {
            hv_msleep(1);
        }
        hv_msleep(100); // let stop() reach join()
        return true;
    }

    virtual void doTask() {
        // only reached if the stop request was lost, end the loop so that join() returns
        setStatus(STOP);
    }
};

class TestThread5 : public HThread {
protected:
    virtual bool doPrepare() { return false; }
};

int main() {
    printf("c-style hthread_create\n");
    hthread_t thread1 = hthread_create(test_thread1, NULL);
    hthread_join(thread1);

    printf("cpp-style override HThread::run\n");
    TestThread2 thread2;
    thread2.start();
    thread2.stop();

    printf("cpp-style override HThread::doTask\n");
    TestThread3 thread3;
    thread3.setSleepPolicy(HThread::SLEEP_UNTIL, 100);
    thread3.start();
    hv_sleep(1);
    thread3.stop();

    printf("stop during doPrepare\n");
    TestThread4 thread4;
    thread4.start();
    thread4.stopping = true;
    thread4.stop();
    if (thread4.dotask_cnt != 0) {
        printf("stop request lost\n");
        return 1;
    }

    printf("doPrepare failed\n");
    TestThread5 thread5;
    thread5.start();
    thread5.thread.join();
    if (thread5.status != HThread::STOP) {
        printf("status is not STOP\n");
        return 1;
    }

    return 0;
}
