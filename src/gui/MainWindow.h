#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QFutureWatcher>
#include <QTimer>
#include "ui_MainWindow.h"
#include "array.h"
#include "models/Target.h"
#include "models/ScanRecord.h"
#include "models/ScanResult.h"
#include "models/ScanSettings.h"
#include "storage/Storage.h"

using namespace std;

class QCloseEvent;

class MainWindow : public QMainWindow {
private:
  Storage& storage;
  Array<Target> targets;
  Ui::MainWindow ui;
  ScanProgress progress;
  ScanReport report;
  ScanRecord scanRecord;
  bool reportReady = false;
  QFutureWatcher<ScanReport> watcher;
  QTimer progressTimer;
  bool scanning = false;

  void refreshTargets();
  bool readTarget(Target& target);
  int selectedRow();
  void addTarget();
  void editTarget();
  void deleteTarget();
  void selectTarget();
  void startScan();
  void finishScan();
  void openHistory();
  void exportReport();
  void manualXssCheck();
  void showReport(const QString& prefix = QString());
  void cancelScan();
  void updateProgress();
  void showPage(int index);
  void setScanning(bool active);
  void closeEvent(QCloseEvent* event) override;

public:
  explicit MainWindow(Storage& storage);
  ~MainWindow();
};

#endif

