#ifndef SCANSETTINGS_H
#define SCANSETTINGS_H

#include <mutex>

using namespace std;

struct ScanSettings {
  int depth = 1;
  int timeout = 10;
  int maxPages = 20;
  int delay = 300;
  bool active = false;
};

class ScanProgress {
private:
  mutable mutex guard;
  bool cancelled = false;
  int completed = 0;
  int scheduled = 0;
  int probes = 0;

public:
  void reset() {
    lock_guard<mutex> lock(guard);
    cancelled = false;
    completed = 0;
    scheduled = 0;
    probes = 0;
  }

  void resetCounts() {
    lock_guard<mutex> lock(guard);
    completed = 0;
    scheduled = 0;
    probes = 0;
  }

  void cancel() {
    lock_guard<mutex> lock(guard);
    cancelled = true;
  }

  bool isCancelled() const {
    lock_guard<mutex> lock(guard);
    return cancelled;
  }

  void addCompleted() {
    lock_guard<mutex> lock(guard);
    completed++;
  }

  void addScheduled() {
    lock_guard<mutex> lock(guard);
    scheduled++;
  }

  void addProbe() {
    lock_guard<mutex> lock(guard);
    probes++;
  }

  void getCounts(int& completedCount, int& scheduledCount, int& probeCount) const {
    lock_guard<mutex> lock(guard);
    completedCount = completed;
    scheduledCount = scheduled;
    probeCount = probes;
  }
};

#endif
