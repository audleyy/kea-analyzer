#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QFutureWatcher>
#include "ui_MainWindow.h"
#include "array.h"
#include "models/Target.h"
#include "models/ScanResult.h"

using namespace std;

class QCloseEvent;

class MainWindow : public QMainWindow {
private:
  Array<Target> targets;
  int nextId = 1;
  Ui::MainWindow ui;
  QFutureWatcher<ScanResult> watcher;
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
  void setScanning(bool active);
  void closeEvent(QCloseEvent* event) override;

public:
  MainWindow();
};

#endif

